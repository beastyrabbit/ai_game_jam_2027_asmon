#include "OutpostEndingUi.h"

#include "Brushes/SlateColorBrush.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostConversationUi.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostHud.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostNpc.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostQuestUi.h"
#include "OutpostScene.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const FString EndingLocNamespace = TEXT("Outpost.EndingUi");

	struct FEndRect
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

	const FOutpostEndingCameraDef* FindCamByName(const FOutpostEndingUiConfig& Config, const TCHAR* Name)
	{
		for (const FOutpostEndingCameraDef& C : Config.Cameras)
		{
			if (C.Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				return &C;
			}
		}
		return Config.Cameras.IsEmpty() ? nullptr : &Config.Cameras[0];
	}
}

// ---------------------------------------------------------------------------
// OutpostEndingUiRules
// ---------------------------------------------------------------------------

namespace OutpostEndingUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostEndingUiConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
			return false;
		}
		FOutpostEndingUiConfig Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, false, &Reason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid ending_ui.json: %s"), *Reason.ToString()); }
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void RegisterLocalization(const FOutpostEndingUiConfig& Config)
	{
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostEndingLocEntry& E : Config.Localization)
		{
			if (E.Key.IsEmpty() || E.En.IsEmpty()) { continue; }
			FPolyglotTextData Poly(ELocalizedTextSourceCategory::Game, EndingLocNamespace, E.Key, E.En, TEXT("en"));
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
		if (FText::FindTextInLiveTable_Advanced(EndingLocNamespace, Key, OutText))
		{
			return OutText;
		}
		return FText::FromString(FallbackEnglish);
	}

	void BuildCreditsRowsFromText(const FString& RawText, TArray<FOutpostEndingCreditRow>& OutRows)
	{
		OutRows.Reset();
		TArray<FOutpostCreditsSection> Sections;
		OutpostMenuRules::ParseCreditsText(RawText, Sections);
		for (int32 s = 0; s < Sections.Num(); ++s)
		{
			const FOutpostCreditsSection& Sec = Sections[s];
			if (s > 0)
			{
				FOutpostEndingCreditRow Spacer;
				Spacer.bIsSpacer = true;
				OutRows.Add(Spacer);
			}
			if (!Sec.Title.IsEmpty())
			{
				FOutpostEndingCreditRow Head;
				Head.Text = Sec.Title;
				Head.bIsHeading = true;
				OutRows.Add(MoveTemp(Head));
			}
			for (const FOutpostCreditsEntry& E : Sec.Entries)
			{
				if (!E.Label.IsEmpty() && !E.Value.IsEmpty())
				{
					FOutpostEndingCreditRow LabelRow;
					LabelRow.Text = E.Label;
					LabelRow.bIsLabel = true;
					OutRows.Add(MoveTemp(LabelRow));

					FOutpostEndingCreditRow ValueRow;
					ValueRow.Text = E.Value;
					OutRows.Add(MoveTemp(ValueRow));
				}
				else
				{
					const FString Only = !E.Label.IsEmpty() ? E.Label : E.Value;
					if (!Only.IsEmpty())
					{
						FOutpostEndingCreditRow LineRow;
						LineRow.Text = Only;
						OutRows.Add(MoveTemp(LineRow));
					}
				}
			}
		}
	}

	bool LoadCreditsRows(const FString& FilePath, TArray<FOutpostEndingCreditRow>& OutRows)
	{
		OutRows.Reset();
		FString Raw;
		if (!FFileHelper::LoadFileToString(Raw, *FilePath))
		{
			return false;
		}
		BuildCreditsRowsFromText(Raw, OutRows);
		return !OutRows.IsEmpty();
	}

	bool LoadCreditsLines(const FString& FilePath, TArray<FString>& OutLines)
	{
		OutLines.Reset();
		TArray<FOutpostEndingCreditRow> Rows;
		if (!LoadCreditsRows(FilePath, Rows))
		{
			return false;
		}
		for (const FOutpostEndingCreditRow& R : Rows)
		{
			OutLines.Add(R.bIsSpacer ? FString() : R.Text);
		}
		return !OutLines.IsEmpty();
	}

	void WrapTextToWidth(const FString& Text, float MaxWidthPx, TFunctionRef<float(const FString&)> MeasureFn, TArray<FString>& OutWrapped)
	{
		OutWrapped.Reset();
		const FString Trimmed = Text.TrimStartAndEnd();
		if (Trimmed.IsEmpty())
		{
			return;
		}
		const float SafeMaxW = FMath::Max(40.f, MaxWidthPx);
		if (MeasureFn(Trimmed) <= SafeMaxW)
		{
			OutWrapped.Add(Trimmed);
			return;
		}

		TArray<FString> Words;
		Trimmed.ParseIntoArrayWS(Words);
		FString Current;
		for (const FString& Word : Words)
		{
			const FString Candidate = Current.IsEmpty() ? Word : (Current + TEXT(" ") + Word);
			if (MeasureFn(Candidate) <= SafeMaxW)
			{
				Current = Candidate;
				continue;
			}
			if (!Current.IsEmpty())
			{
				OutWrapped.Add(Current);
				Current.Reset();
			}
			if (MeasureFn(Word) <= SafeMaxW)
			{
				Current = Word;
			}
			else
			{
				// Break long unspaced tokens (such as URLs) safely so they never clip horizontally.
				FString Chunk;
				for (int32 i = 0; i < Word.Len(); ++i)
				{
					FString Next = Chunk;
					Next.AppendChar(Word[i]);
					if (!Chunk.IsEmpty() && MeasureFn(Next) > SafeMaxW)
					{
						OutWrapped.Add(Chunk);
						Chunk.Reset();
					}
					Chunk.AppendChar(Word[i]);
				}
				Current = Chunk;
			}
		}
		if (!Current.IsEmpty())
		{
			OutWrapped.Add(Current);
		}
	}
}

// ---------------------------------------------------------------------------
// FOutpostEndingSequencer
// ---------------------------------------------------------------------------

void FOutpostEndingSequencer::Reset()
{
	Phase = EOutpostEndingPhase::None;
	PhaseElapsedSeconds = 0.f;
	TotalRoofSeconds = 0.f;
	DisplayedPostsCount = 412;
	bH911Passed = false;
	bAllHorizonTargetsActivated = false;
	bEndingUnlocked = false;
	bUseServerHorizonAuthority = false;
	TimeSinceH911 = 0.f;
	ActivatedSwitches.Reset();
	ActivatedRings.Reset();
	SafeArrivalActivatedAt = -1.f;
	CreditsScrollPx = 0.f;
	bFastForwardHeld = false;
	SelectedFinalButton = 0;
}

void FOutpostEndingSequencer::StartRoofScene(bool bReducedMotion, const FOutpostEndingUiConfig& Config)
{
	Phase = EOutpostEndingPhase::RoofScene;
	PhaseElapsedSeconds = 0.f;
	TotalRoofSeconds = 0.f;
	DisplayedPostsCount = Config.PostsStartCount;
	bH911Passed = false;
	bAllHorizonTargetsActivated = false;
	bEndingUnlocked = false;
	bUseServerHorizonAuthority = false;
	TimeSinceH911 = 0.f;
	ActivatedSwitches.Reset();
	ActivatedRings.Reset();
	SafeArrivalActivatedAt = -1.f;
	bFastForwardHeld = false;
	(void)bReducedMotion;
}

void FOutpostEndingSequencer::StartTitleCard(const FOutpostEndingUiConfig& Config)
{
	Phase = EOutpostEndingPhase::TitleCard;
	PhaseElapsedSeconds = 0.f;
	DisplayedPostsCount = Config.PostsStartCount;
	bFastForwardHeld = false;
}

void FOutpostEndingSequencer::StartCredits(const FOutpostEndingUiConfig& Config)
{
	Phase = EOutpostEndingPhase::Credits;
	PhaseElapsedSeconds = 0.f;
	DisplayedPostsCount = Config.PostsEndCount;
	CreditsScrollPx = 0.f;
	bFastForwardHeld = false;
}

void FOutpostEndingSequencer::StartFinalScreen(const FOutpostEndingUiConfig& Config)
{
	Phase = EOutpostEndingPhase::FinalScreen;
	PhaseElapsedSeconds = 0.f;
	DisplayedPostsCount = Config.PostsEndCount;
	SelectedFinalButton = 0;
	bFastForwardHeld = false;
}

void FOutpostEndingSequencer::NotifyH911Completed()
{
	if (!bH911Passed)
	{
		bH911Passed = true;
		TimeSinceH911 = 0.f;
	}
}

bool FOutpostEndingSequencer::AreAllHorizonTargetsActivated(const FOutpostEndingUiConfig& Config) const
{
	for (const FString& SwStr : Config.SwitchOrder)
	{
		const FName Sw(*SwStr);
		if (!Sw.IsNone() && !ActivatedSwitches.Contains(Sw))
		{
			return false;
		}
	}
	for (const FOutpostEndingRingDelayDef& R : Config.RingDelays)
	{
		if (!ActivatedRings.Contains(R.RingIndex))
		{
			return false;
		}
	}
	return true;
}

void FOutpostEndingSequencer::NotifyCampaignEndingUnlocked(
	const FOutpostEndingUiConfig& Config,
	TArray<FName>& OutNewSwitches,
	TArray<int32>& OutNewRings)
{
	bEndingUnlocked = true;
	bH911Passed = true;
	for (const FString& SwStr : Config.SwitchOrder)
	{
		const FName Sw(*SwStr);
		if (!Sw.IsNone() && !ActivatedSwitches.Contains(Sw))
		{
			ActivatedSwitches.Add(Sw);
			OutNewSwitches.Add(Sw);
		}
	}
	for (const FOutpostEndingRingDelayDef& R : Config.RingDelays)
	{
		if (!ActivatedRings.Contains(R.RingIndex))
		{
			ActivatedRings.Add(R.RingIndex);
			OutNewRings.Add(R.RingIndex);
		}
	}
	bAllHorizonTargetsActivated = true;
	if (Phase == EOutpostEndingPhase::None || Phase == EOutpostEndingPhase::RoofScene)
	{
		StartTitleCard(Config);
	}
}

void FOutpostEndingSequencer::SkipCurrentPhase(
	const FOutpostEndingUiConfig& Config,
	TArray<FName>& OutNewSwitches,
	TArray<int32>& OutNewRings)
{
	if (Phase == EOutpostEndingPhase::RoofScene)
	{
		// Finding 2 (a736475): Never shortcut RoofScene -> TitleCard before authoritative bShouldShowEnding unlocks the ending.
		// During RoofScene, Esc/B skips only through the dialog system (handled in UOutpostEndingSubsystem::SkipCurrentPhase).
		if (bEndingUnlocked)
		{
			NotifyCampaignEndingUnlocked(Config, OutNewSwitches, OutNewRings);
		}
		return;
	}
	else if (Phase == EOutpostEndingPhase::TitleCard)
	{
		StartCredits(Config);
	}
	else if (Phase == EOutpostEndingPhase::Credits)
	{
		StartFinalScreen(Config);
	}
}

void FOutpostEndingSequencer::SyncHorizonFromServer(
	const FOutpostEndingHorizonState& ServerHorizon,
	double ServerNow,
	const FOutpostEndingUiConfig& Config,
	TArray<FName>& OutNewSwitches,
	TArray<int32>& OutNewRings)
{
	bUseServerHorizonAuthority = true;
	auto ActivateSwitch = [&](const TCHAR* Name)
	{
		const FName Sw(Name);
		if (!ActivatedSwitches.Contains(Sw))
		{
			ActivatedSwitches.Add(Sw);
			OutNewSwitches.Add(Sw);
		}
	};

	if (ServerHorizon.bForbearanceLit)
	{
		if (!bH911Passed) { NotifyH911Completed(); }
		ActivateSwitch(TEXT("h9_forbearance"));
	}
	if (ServerHorizon.bDeepKindnessLit)
	{
		if (!bH911Passed) { NotifyH911Completed(); }
		ActivateSwitch(TEXT("h9_deep_kindness"));
	}
	if (ServerHorizon.bSafeArrivalLit)
	{
		if (!bH911Passed) { NotifyH911Completed(); }
		ActivateSwitch(TEXT("h9_safe_arrival"));
		if (SafeArrivalActivatedAt < 0.f)
		{
			SafeArrivalActivatedAt = TimeSinceH911;
		}
		const float ServerDelta = (ServerHorizon.SafeArrivalStartServerTime > 0.0 && ServerNow >= ServerHorizon.SafeArrivalStartServerTime)
			? static_cast<float>(ServerNow - ServerHorizon.SafeArrivalStartServerTime)
			: 0.f;
		const float LocalDelta = FMath::Max(0.f, TimeSinceH911 - SafeArrivalActivatedAt);
		const float SinceSafe = FMath::Max(ServerDelta, LocalDelta);
		for (const FOutpostEndingRingDelayDef& R : Config.RingDelays)
		{
			const float Delay = ServerHorizon.RingOffsetsSeconds.IsValidIndex(R.RingIndex)
				? ServerHorizon.RingOffsetsSeconds[R.RingIndex]
				: R.DelaySeconds;
			if (SinceSafe >= Delay && !ActivatedRings.Contains(R.RingIndex))
			{
				ActivatedRings.Add(R.RingIndex);
				OutNewRings.Add(R.RingIndex);
			}
		}
	}
	bAllHorizonTargetsActivated = AreAllHorizonTargetsActivated(Config);
}

void FOutpostEndingSequencer::Tick(
	float DeltaSeconds,
	bool bReducedMotion,
	const FOutpostEndingUiConfig& Config,
	TArray<FName>& OutNewSwitches,
	TArray<int32>& OutNewRings)
{
	const float Dt = FMath::Max(0.f, DeltaSeconds);
	if (Phase == EOutpostEndingPhase::None)
	{
		return;
	}
	PhaseElapsedSeconds += Dt;

	if (Phase == EOutpostEndingPhase::RoofScene)
	{
		TotalRoofSeconds += Dt;
		// Findings A2, A3 & KO1-4:
		// In live worlds (bUseServerHorizonAuthority == true), the server's UOutpostDialogSubsystem + AOutpostQuestState::EndingHorizonState
		// drives the single H9-11 pause and horizon switches identically in solo and co-op.
		// Only standalone sequencer unit tests without a QuestState fall back to the local SwitchTimes schedule.
		if (bH911Passed)
		{
			TimeSinceH911 += Dt;
			if (!bUseServerHorizonAuthority)
			{
				const float SwitchTimes[3] = { 0.5f, 4.5f, 8.5f };
				for (int32 i = 0; i < Config.SwitchOrder.Num() && i < 3; ++i)
				{
					if (TimeSinceH911 >= SwitchTimes[i])
					{
						const FName Sw(*Config.SwitchOrder[i]);
						if (!Sw.IsNone() && !ActivatedSwitches.Contains(Sw))
						{
							ActivatedSwitches.Add(Sw);
							OutNewSwitches.Add(Sw);
							if (Sw == FName(TEXT("h9_safe_arrival")))
							{
								SafeArrivalActivatedAt = TimeSinceH911;
							}
						}
					}
				}
			}

			// Stagger M_H9_Ring1..3 and Anflugring1..3 by 0.0 s, 0.38 s, 0.76 s once h9_safe_arrival is lit
			if (SafeArrivalActivatedAt >= 0.f)
			{
				const float SinceSafe = TimeSinceH911 - SafeArrivalActivatedAt;
				for (const FOutpostEndingRingDelayDef& R : Config.RingDelays)
				{
					if (SinceSafe >= R.DelaySeconds && !ActivatedRings.Contains(R.RingIndex))
					{
						ActivatedRings.Add(R.RingIndex);
						OutNewRings.Add(R.RingIndex);
					}
				}
			}

			bAllHorizonTargetsActivated = AreAllHorizonTargetsActivated(Config);
		}
	}
	else if (Phase == EOutpostEndingPhase::TitleCard)
	{
		// Count "Posts gone quiet" from 412 down to 411 halfway through the 7 s title card
		DisplayedPostsCount = (PhaseElapsedSeconds >= 2.6f) ? Config.PostsEndCount : Config.PostsStartCount;
		if (PhaseElapsedSeconds >= FMath::Max(2.f, Config.TitleDurationSeconds))
		{
			StartCredits(Config);
		}
	}
	else if (Phase == EOutpostEndingPhase::Credits)
	{
		if (!bReducedMotion)
		{
			const float BaseSpeed = FMath::Max(20.f, CreditsTotalHeightPx / FMath::Max(10.f, Config.CreditsDurationSeconds));
			const float Mult = bFastForwardHeld ? 3.5f : 1.0f;
			CreditsScrollPx += BaseSpeed * Mult * Dt;
			if (CreditsScrollPx >= CreditsTotalHeightPx)
			{
				StartFinalScreen(Config);
			}
		}
	}
}

void FOutpostEndingSequencer::EvaluateRoofCamera(
	bool bReducedMotion,
	const FOutpostEndingUiConfig& Config,
	FVector& OutEyeCm,
	FVector& OutAimCm,
	float& OutHfov) const
{
	const FOutpostEndingCameraDef* Wide = FindCamByName(Config, TEXT("wide"));
	if (bReducedMotion || Phase != EOutpostEndingPhase::RoofScene)
	{
		if (Wide)
		{
			OutEyeCm = Wide->Eye();
			OutAimCm = Wide->Aim();
			OutHfov = Wide->Hfov;
		}
		return;
	}

	const FOutpostEndingCameraDef* Shoulder = FindCamByName(Config, TEXT("shoulder"));
	const FOutpostEndingCameraDef* Rail = FindCamByName(Config, TEXT("rail"));
	const FOutpostEndingCameraDef* Forb = FindCamByName(Config, TEXT("Forbearance"));
	const FOutpostEndingCameraDef* Kind = FindCamByName(Config, TEXT("DeepKindness"));
	const FOutpostEndingCameraDef* Safe = FindCamByName(Config, TEXT("SafeArrival"));

	auto SmoothBlend = [&](const FOutpostEndingCameraDef* A, const FOutpostEndingCameraDef* B, float Alpha)
	{
		if (!A || !B) { return; }
		const float T = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Alpha, 0.f, 1.f));
		OutEyeCm = FMath::Lerp(A->Eye(), B->Eye(), T);
		OutAimCm = FMath::Lerp(A->Aim(), B->Aim(), T);
		OutHfov = FMath::Lerp(A->Hfov, B->Hfov, T);
	};

	if (!bH911Passed)
	{
		// Move smoothly from shoulder along cameraPathCm to rail
		const float T = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(PhaseElapsedSeconds / 4.5f, 0.f, 1.f));
		if (Config.CameraPathCm.Num() >= 3)
		{
			const FVector P0 = Config.CameraPathCm[0].ToVector();
			const FVector P1 = Config.CameraPathCm[1].ToVector();
			const FVector P2 = Config.CameraPathCm[2].ToVector();
			const float Inv = 1.f - T;
			OutEyeCm = Inv * Inv * P0 + 2.f * Inv * T * P1 + T * T * P2;
		}
		else if (Shoulder && Rail)
		{
			OutEyeCm = FMath::Lerp(Shoulder->Eye(), Rail->Eye(), T);
		}
		if (Shoulder && Rail)
		{
			OutAimCm = FMath::Lerp(Shoulder->Aim(), Rail->Aim(), T);
			OutHfov = FMath::Lerp(Shoulder->Hfov, Rail->Hfov, T);
		}
		return;
	}

	// Pan smoothly across the 3 distant landmarks in order, finishing on wide.
	if (bUseServerHorizonAuthority)
	{
		if (TimeSinceH911 < 0.9f) { SmoothBlend(Rail, Forb, TimeSinceH911 / 0.7f); }
		else if (TimeSinceH911 < 1.8f) { SmoothBlend(Forb, Kind, (TimeSinceH911 - 0.9f) / 0.7f); }
		else if (TimeSinceH911 < 2.6f) { SmoothBlend(Kind, Safe, (TimeSinceH911 - 1.8f) / 0.6f); }
		else { SmoothBlend(Safe, Wide, (TimeSinceH911 - 2.6f) / 1.2f); }
		return;
	}
	if (TimeSinceH911 < 4.5f) { SmoothBlend(Rail, Forb, TimeSinceH911 / 1.8f); }
	else if (TimeSinceH911 < 8.5f) { SmoothBlend(Forb, Kind, (TimeSinceH911 - 4.5f) / 1.8f); }
	else if (TimeSinceH911 < 13.0f) { SmoothBlend(Kind, Safe, (TimeSinceH911 - 8.5f) / 1.8f); }
	else { SmoothBlend(Safe, Wide, (TimeSinceH911 - 13.0f) / 2.5f); }
}

// ---------------------------------------------------------------------------
// SOutpostEndingWidget (pure Slate)
// ---------------------------------------------------------------------------

class SOutpostEndingWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostEndingWidget)
		: _Owner(nullptr)
	{}
		SLATE_ARGUMENT(UOutpostEndingSubsystem*, Owner)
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
		UOutpostEndingSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsEndingActive()) { return false; }
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance()); Menu && Menu->IsMenuOpen())
		{
			return false;
		}
		const FKey Key = KeyEvent.GetKey();
		const EOutpostEndingPhase Phase = Owner->GetPhase();

		if (Phase == EOutpostEndingPhase::Credits)
		{
			if (Key == EKeys::SpaceBar || Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Bottom)
			{
				Owner->SetFastForwardHeld(true);
				return true;
			}
			if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down)
			{
				Owner->ScrollCreditsManual(52.f);
				return true;
			}
			if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up)
			{
				Owner->ScrollCreditsManual(-52.f);
				return true;
			}
		}

		if (KeyEvent.IsRepeat()) { return true; }

		if (Phase != EOutpostEndingPhase::FinalScreen)
		{
			if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
			{
				Owner->SkipCurrentPhase();
				return true;
			}
			return true;
		}

		// FinalScreen: 0 = Keep playing, 1 = Credits, 2 = Main menu
		const int32 Cur = Owner->GetSequencer().SelectedFinalButton;
		if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left)
		{
			Owner->SelectFinalButton((Cur + 2) % 3);
			return true;
		}
		if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Tab)
		{
			Owner->SelectFinalButton((Cur + 1) % 3);
			return true;
		}
		if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			Owner->ActivateSelectedFinalButton();
			return true;
		}
		if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
		{
			Owner->KeepPlaying();
			return true;
		}
		return true;
	}

	bool HandleKeyUp(const FKeyEvent& KeyEvent)
	{
		UOutpostEndingSubsystem* Owner = OwnerPtr.Get();
		if (Owner && Owner->GetPhase() == EOutpostEndingPhase::Credits)
		{
			const FKey Key = KeyEvent.GetKey();
			if (Key == EKeys::SpaceBar || Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Bottom)
			{
				Owner->SetFastForwardHeld(false);
			}
		}
		return false;
	}

	bool HandleAnalogInput(const FAnalogInputEvent& AnalogEvent)
	{
		UOutpostEndingSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsEndingActive()) { return false; }
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance()); Menu && Menu->IsMenuOpen())
		{
			return false;
		}
		const FKey Key = AnalogEvent.GetKey();
		const float Val = AnalogEvent.GetAnalogValue();
		const EOutpostEndingPhase Phase = Owner->GetPhase();

		if (Phase == EOutpostEndingPhase::Credits && (Key == EKeys::Gamepad_LeftY || Key == EKeys::Gamepad_RightY))
		{
			if (FMath::Abs(Val) >= 0.25f)
			{
				Owner->ScrollCreditsManual(-Val * 18.f);
			}
			return true;
		}
		if (Phase == EOutpostEndingPhase::FinalScreen && Key == EKeys::Gamepad_LeftX)
		{
			if (FMath::Abs(Val) < 0.55f)
			{
				LastAnalogDirX = 0;
				return true;
			}
			const int32 Dir = (Val > 0.f) ? 1 : -1;
			const double Now = FPlatformTime::Seconds();
			if (Dir != LastAnalogDirX || Now >= NextAnalogRepeatSec)
			{
				LastAnalogDirX = Dir;
				NextAnalogRepeatSec = Now + 0.26;
				const int32 Cur = Owner->GetSequencer().SelectedFinalButton;
				Owner->SelectFinalButton((Cur + (Dir > 0 ? 1 : 2)) % 3);
			}
			return true;
		}
		return false;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostEndingSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsEndingActive() || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		if (Owner->GetPhase() == EOutpostEndingPhase::Credits)
		{
			Owner->SetFastForwardHeld(true);
			return FReply::Handled();
		}
		if (Owner->GetPhase() == EOutpostEndingPhase::FinalScreen)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				if (CachedFinalButtons[i].Contains(Pos))
				{
					Owner->SelectFinalButton(i);
					Owner->ActivateSelectedFinalButton();
					return FReply::Handled();
				}
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
	{
		if (UOutpostEndingSubsystem* Owner = OwnerPtr.Get())
		{
			Owner->SetFastForwardHeld(false);
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& MouseEvent) override
	{
		if (UOutpostEndingSubsystem* Owner = OwnerPtr.Get(); Owner && Owner->GetPhase() == EOutpostEndingPhase::Credits)
		{
			Owner->ScrollCreditsManual(-MouseEvent.GetWheelDelta() * 64.f);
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
		const UOutpostEndingSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsEndingActive() || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}
		const FVector2f View(AllottedGeometry.GetLocalSize());
		if (View.X < 64.f || View.Y < 64.f) { return LayerId; }

		const FOutpostEndingUiConfig& Cfg = Owner->GetConfig();
		const FOutpostEndingSequencer& Seq = Owner->GetSequencer();
		const float S = FMath::Min(View.X / FMath::Max(1.f, Cfg.ReferenceWidth), View.Y / FMath::Max(1.f, Cfg.ReferenceHeight));
		EnsureFonts(S);

		const FSlateRenderTransform& T = AllottedGeometry.GetAccumulatedRenderTransform();
		const FSlateResourceHandle WhiteHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);
		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
		const UOutpostSettings* Settings = UOutpostSettings::Get(Owner->GetGameInstance());
		const bool bReducedMotion = Settings && Settings->IsReducedMotionEnabled();

		const FLinearColor PanelBg(0.045f, 0.040f, 0.036f, 0.88f);
		const FLinearColor Border(0.435f, 0.400f, 0.345f, 1.f);
		const FLinearColor Ink(0.941f, 0.902f, 0.808f, 1.f);
		const FLinearColor InkBright(1.f, 0.965f, 0.863f, 1.f);
		const FLinearColor Dim(0.710f, 0.667f, 0.569f, 1.f);
		const FLinearColor Gold(1.f, 0.776f, 0.361f, 1.f);

		if (Seq.Phase == EOutpostEndingPhase::RoofScene)
		{
			// Clean live roof view with live H9-07..H9-14 subtitle band (respecting subtitle setting) and subtle skip hint
			FString SubSpeaker, SubText;
			const bool bShowSubs = !Settings || Settings->GetData().bSubtitles;
			if (bShowSubs && Owner->GetActiveRoofSubtitle(SubSpeaker, SubText))
			{
				const float BandW = FMath::Min(1080.f * S, View.X - 160.f * S);
				const float BandH = 84.f * S;
				const float BandX = (View.X - BandW) * 0.5f;
				const float BandY = View.Y - BandH - 56.f * S;
				Verts.Reset(); Indices.Reset();
				AppendRect(T, BandX, BandY, BandW, BandH, FLinearColor(0.03f, 0.028f, 0.025f, 0.78f));
				AppendOutline(T, BandX, BandY, BandW, BandH, 1.5f * S, Border);
				Flush(OutDrawElements, LayerId++, WhiteHandle);
				if (!SubSpeaker.IsEmpty())
				{
					DrawText(AllottedGeometry, OutDrawElements, LayerId, SubSpeaker, FontSmall,
						FVector2f(View.X * 0.5f, BandY + 22.f * S), 0.5f, 0.5f, Gold);
				}
				DrawText(AllottedGeometry, OutDrawElements, LayerId, SubText, FontBody,
					FVector2f(View.X * 0.5f, BandY + 56.f * S), 0.5f, 0.5f, InkBright);
			}
			DrawText(AllottedGeometry, OutDrawElements, LayerId,
				OutpostEndingUiRules::GetLocalizedText(TEXT("SkipHint"), TEXT("Esc / B: Skip")).ToString(),
				FontSmall, FVector2f(View.X - 48.f * S, View.Y - 36.f * S), 1.f, 1.f, Dim);
			return LayerId + 1;
		}

		if (Seq.Phase == EOutpostEndingPhase::TitleCard)
		{
			Verts.Reset(); Indices.Reset();
			AppendRect(T, 0.f, 0.f, View.X, View.Y, FLinearColor(0.02f, 0.018f, 0.016f, 0.56f));
			Flush(OutDrawElements, LayerId++, WhiteHandle);

			const float Cx = View.X * 0.5f;
			const float Cy = View.Y * 0.42f;
			DrawText(AllottedGeometry, OutDrawElements, LayerId,
				OutpostEndingUiRules::GetLocalizedText(TEXT("GameTitle"), TEXT("DOWN COMES HEAVEN")).ToString(),
				FontTitle, FVector2f(Cx, Cy - 42.f * S), 0.5f, 0.5f, InkBright);

			const FString CounterLine = FString::Printf(TEXT("%s:  %d"),
				*OutpostEndingUiRules::GetLocalizedText(TEXT("PostsGoneQuiet"), TEXT("Posts gone quiet")).ToString(),
				Seq.DisplayedPostsCount);
			DrawText(AllottedGeometry, OutDrawElements, LayerId, CounterLine, FontCounter, FVector2f(Cx, Cy + 44.f * S), 0.5f, 0.5f, Gold);

			DrawText(AllottedGeometry, OutDrawElements, LayerId,
				OutpostEndingUiRules::GetLocalizedText(TEXT("EndOfChapterOne"), TEXT("End of chapter one")).ToString(),
				FontSub, FVector2f(Cx, Cy + 104.f * S), 0.5f, 0.5f, Ink);

			DrawText(AllottedGeometry, OutDrawElements, LayerId,
				OutpostEndingUiRules::GetLocalizedText(TEXT("SkipHint"), TEXT("Esc / B: Skip")).ToString(),
				FontSmall, FVector2f(View.X - 48.f * S, View.Y - 36.f * S), 1.f, 1.f, Dim);
			return LayerId + 1;
		}

		if (Seq.Phase == EOutpostEndingPhase::Credits)
		{
			const float SafeX = FMath::Max(64.f * S, (View.X - 1920.f * S) * 0.5f + 64.f * S);
			const float SafeR = View.X - SafeX;
			const float ImgW = FMath::Min(760.f * S, (SafeR - SafeX) * 0.45f);
			const float ImgH = ImgW * 0.5625f;
			const float ImgY = (View.Y - ImgH) * 0.5f;

			const float ListX = SafeX + ImgW + 56.f * S;
			const float ListW = FMath::Max(320.f * S, SafeR - ListX);
			const float ListTop = 76.f * S;
			const float ListH = View.Y - 156.f * S;

			Verts.Reset(); Indices.Reset();
			AppendRect(T, 0.f, 0.f, View.X, View.Y, FLinearColor(0.025f, 0.022f, 0.020f, 0.90f));
			AppendRect(T, SafeX, ImgY, ImgW, ImgH, PanelBg);
			AppendOutline(T, SafeX, ImgY, ImgW, ImgH, 2.f * S, Border);
			Flush(OutDrawElements, LayerId++, WhiteHandle);

			// Left: active journey screenshot (6 fixed spots from arrival to Post Relief)
			const int32 SlideCount = FMath::Max(1, Cfg.CreditSlides.Num());
			const float Frac = FMath::Clamp(Seq.CreditsScrollPx / FMath::Max(1.f, Seq.CreditsTotalHeightPx), 0.f, 0.999f);
			const int32 SlideIdx = FMath::Clamp(FMath::FloorToInt(Frac * SlideCount), 0, SlideCount - 1);
			if (const FSlateBrush* SlideBrush = Owner->GetSlideBrush(SlideIdx))
			{
				FSlateDrawElement::MakeBox(
					OutDrawElements,
					LayerId++,
					AllottedGeometry.ToPaintGeometry(FVector2f(ImgW - 4.f * S, ImgH - 4.f * S), FSlateLayoutTransform(FVector2f(SafeX + 2.f * S, ImgY + 2.f * S))),
					SlideBrush,
					ESlateDrawEffect::None,
					FLinearColor::White);
			}
			if (Cfg.CreditSlides.IsValidIndex(SlideIdx))
			{
				const FOutpostEndingSlideDef& Sl = Cfg.CreditSlides[SlideIdx];
				const FString Cap = (bGerman && !Sl.CaptionDe.IsEmpty()) ? Sl.CaptionDe : Sl.CaptionEn;
				DrawText(AllottedGeometry, OutDrawElements, LayerId, Cap, FontSmall, FVector2f(SafeX, ImgY + ImgH + 16.f * S), 0.f, 0.f, Gold);
			}

			// Right: scrolling credits parsed via OutpostMenuRules::ParseCreditsText and wrapped to ListW
			OutDrawElements.PushClip(FSlateClippingZone(AllottedGeometry.ToPaintGeometry(
				FVector2f(ListW, ListH), FSlateLayoutTransform(FVector2f(ListX, ListTop)))));
			const TSharedRef<FSlateFontMeasure> MeasureSvc = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const TArray<FOutpostEndingCreditRow>& Rows = Owner->GetCreditsRows();
			const float WrapWidth = FMath::Max(120.f * S, ListW - 16.f * S);
			const float HeadingStep = 34.f * S;
			const float LabelStep = 25.f * S;
			const float BodyStep = 24.f * S;
			const float SpacerStep = 18.f * S;
			const float StartOffset = bReducedMotion ? 16.f * S : (ListH * 0.65f);
			float ContentHeight = 0.f;
			float Y = ListTop + StartOffset - Seq.CreditsScrollPx;
			TArray<FString> Wrapped;
			for (const FOutpostEndingCreditRow& Row : Rows)
			{
				if (Row.bIsSpacer)
				{
					Y += SpacerStep;
					ContentHeight += SpacerStep;
					continue;
				}
				const FSlateFontInfo& RowFont = Row.bIsHeading ? FontSub : FontSmall;
				const float RowStep = Row.bIsHeading ? HeadingStep : (Row.bIsLabel ? LabelStep : BodyStep);
				const FLinearColor RowCol = Row.bIsHeading ? Gold : (Row.bIsLabel ? InkBright : Ink);
				OutpostEndingUiRules::WrapTextToWidth(Row.Text, WrapWidth,
					[&](const FString& Candidate) -> float
					{
						return static_cast<float>(MeasureSvc->Measure(Candidate, RowFont).X);
					},
					Wrapped);
				for (const FString& Line : Wrapped)
				{
					if (Y + RowStep >= ListTop - 24.f * S && Y <= ListTop + ListH + 24.f * S)
					{
						DrawText(AllottedGeometry, OutDrawElements, LayerId, Line, RowFont,
							FVector2f(ListX, Y), 0.f, 0.f, RowCol);
					}
					Y += RowStep;
					ContentHeight += RowStep;
				}
				if (!Row.bIsHeading && !Row.bIsLabel)
				{
					Y += 6.f * S;
					ContentHeight += 6.f * S;
				}
			}
			OutDrawElements.PopClip();
			const float TotalScrollNeeded = bReducedMotion
				? FMath::Max(0.f, ContentHeight - ListH + 48.f * S)
				: (StartOffset + ContentHeight + 80.f * S);
			Owner->UpdateMeasuredCreditsHeight(TotalScrollNeeded);

			const FString Hint = bReducedMotion
				? OutpostEndingUiRules::GetLocalizedText(TEXT("ReducedMotionScroll"), TEXT("Scroll manually (Wheel / Arrows / Stick)   Esc / B: Continue")).ToString()
				: OutpostEndingUiRules::GetLocalizedText(TEXT("HoldToSpeed"), TEXT("Hold Space / A: Faster   Esc / B: Skip")).ToString();
			DrawText(AllottedGeometry, OutDrawElements, LayerId, Hint, FontSmall, FVector2f(View.X - 48.f * S, View.Y - 36.f * S), 1.f, 1.f, Dim);
			return LayerId + 1;
		}

		// FinalScreen: "Thank you for playing." + Keep playing / Credits / Main menu over live world
		const float CardW = FMath::Min(820.f * S, View.X - 96.f * S);
		const float CardH = 380.f * S;
		const float Cx = View.X * 0.5f;
		const float CardX = Cx - CardW * 0.5f;
		const float CardY = (View.Y - CardH) * 0.5f;

		const float BtnW = 224.f * S;
		const float BtnH = 56.f * S;
		const float BtnGap = 20.f * S;
		const float TotalBtnW = BtnW * 3.f + BtnGap * 2.f;
		const float BtnStartX = Cx - TotalBtnW * 0.5f;
		const float BtnY = CardY + CardH - 86.f * S;

		Verts.Reset(); Indices.Reset();
		AppendRect(T, 0.f, 0.f, View.X, View.Y, FLinearColor(0.02f, 0.018f, 0.016f, 0.52f));
		AppendRect(T, CardX, CardY, CardW, CardH, PanelBg);
		AppendOutline(T, CardX, CardY, CardW, CardH, 2.f * S, Border);
		AppendRect(T, CardX, CardY, CardW, 3.f * S, Gold);

		for (int32 i = 0; i < 3; ++i)
		{
			CachedFinalButtons[i] = { BtnStartX + i * (BtnW + BtnGap), BtnY, BtnW, BtnH };
			const bool bSel = (i == Seq.SelectedFinalButton);
			AppendRect(T, CachedFinalButtons[i].Left, CachedFinalButtons[i].Top, BtnW, BtnH,
				bSel ? FLinearColor(0.22f, 0.17f, 0.09f, 0.98f) : FLinearColor(0.10f, 0.09f, 0.08f, 0.94f));
			AppendOutline(T, CachedFinalButtons[i].Left, CachedFinalButtons[i].Top, BtnW, BtnH,
				bSel ? 2.5f * S : 1.5f * S, bSel ? Gold : Border);
		}
		Flush(OutDrawElements, LayerId++, WhiteHandle);

		DrawText(AllottedGeometry, OutDrawElements, LayerId,
			OutpostEndingUiRules::GetLocalizedText(TEXT("ThankYou"), TEXT("Thank you for playing.")).ToString(),
			FontTitle, FVector2f(Cx, CardY + 62.f * S), 0.5f, 0.5f, InkBright);

		const FString SubLine = FString::Printf(TEXT("%s: %d   ·   %s"),
			*OutpostEndingUiRules::GetLocalizedText(TEXT("PostsGoneQuiet"), TEXT("Posts gone quiet")).ToString(),
			Cfg.PostsEndCount,
			*OutpostEndingUiRules::GetLocalizedText(TEXT("EndOfChapterOne"), TEXT("End of chapter one")).ToString());
		DrawText(AllottedGeometry, OutDrawElements, LayerId, SubLine, FontSub, FVector2f(Cx, CardY + 132.f * S), 0.5f, 0.5f, Gold);

		FString StatsLine = FString::Printf(TEXT("%s: %s   ·   %s: %d"),
			*OutpostEndingUiRules::GetLocalizedText(TEXT("PlaytimeLabel"), TEXT("Playtime")).ToString(),
			*Owner->GetFormattedPlaytime(),
			*OutpostEndingUiRules::GetLocalizedText(TEXT("QuestsDoneLabel"), TEXT("Quests completed")).ToString(),
			Owner->GetCompletedQuests());
		if (Owner->GetTotalSideQuests() > 0)
		{
			StatsLine += FString::Printf(TEXT("   ·   %s: %d/%d"),
				*OutpostEndingUiRules::GetLocalizedText(TEXT("SideQuestsDoneLabel"), TEXT("Side quests")).ToString(),
				Owner->GetCompletedSideQuests(),
				Owner->GetTotalSideQuests());
		}
		DrawText(AllottedGeometry, OutDrawElements, LayerId, StatsLine, FontBody, FVector2f(Cx, CardY + 190.f * S), 0.5f, 0.5f, Ink);

		const FString BtnLabels[3] = {
			OutpostEndingUiRules::GetLocalizedText(TEXT("KeepPlaying"), TEXT("Keep playing")).ToString(),
			OutpostEndingUiRules::GetLocalizedText(TEXT("Credits"), TEXT("Credits")).ToString(),
			OutpostEndingUiRules::GetLocalizedText(TEXT("MainMenu"), TEXT("Main menu")).ToString()
		};
		for (int32 i = 0; i < 3; ++i)
		{
			DrawText(AllottedGeometry, OutDrawElements, LayerId, BtnLabels[i], FontBody,
				FVector2f(CachedFinalButtons[i].Left + BtnW * 0.5f, CachedFinalButtons[i].Top + BtnH * 0.5f),
				0.5f, 0.5f, i == Seq.SelectedFinalButton ? InkBright : Ink);
		}
		return LayerId + 1;
	}

private:
	void LoadFonts()
	{
		const UOutpostEndingSubsystem* Owner = OwnerPtr.Get();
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
		FontTitle = MakeInfo(DisplayFont, 54.f);
		FontCounter = MakeInfo(DisplayFont, 34.f);
		FontSub = MakeInfo(DisplayFont, 24.f);
		FontBody = MakeInfo(BodyFont, 20.f);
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

	void AppendOutline(const FSlateRenderTransform& T, float X, float Y, float W, float H, float Thick, const FLinearColor& C) const
	{
		AppendRect(T, X, Y, W, Thick, C);
		AppendRect(T, X, Y + H - Thick, W, Thick, C);
		AppendRect(T, X, Y + Thick, Thick, H - 2.f * Thick, C);
		AppendRect(T, X + W - Thick, Y + Thick, Thick, H - 2.f * Thick, C);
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

	TWeakObjectPtr<UOutpostEndingSubsystem> OwnerPtr;
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;
	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);

	mutable float CachedScale = -1.f;
	mutable FSlateFontInfo FontTitle;
	mutable FSlateFontInfo FontCounter;
	mutable FSlateFontInfo FontSub;
	mutable FSlateFontInfo FontBody;
	mutable FSlateFontInfo FontSmall;

	mutable FEndRect CachedFinalButtons[3];
	mutable int32 LastAnalogDirX = 0;
	mutable double NextAnalogRepeatSec = 0.0;
	mutable TArray<FSlateVertex> Verts;
	mutable TArray<SlateIndex> Indices;
};

// ---------------------------------------------------------------------------
// Input processor for I6c
// ---------------------------------------------------------------------------

class FOutpostEndingInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostEndingInputProcessor(UOutpostEndingSubsystem* InOwner) : OwnerPtr(InOwner) {}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		if (UOutpostEndingSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostEndingWidget>(W)->HandleKeyDown(InKeyEvent);
			}
		}
		return false;
	}
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		if (UOutpostEndingSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostEndingWidget>(W)->HandleKeyUp(InKeyEvent);
			}
		}
		return false;
	}
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& InAnalogEvent) override
	{
		if (UOutpostEndingSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostEndingWidget>(W)->HandleAnalogInput(InAnalogEvent);
			}
		}
		return false;
	}

private:
	TWeakObjectPtr<UOutpostEndingSubsystem> OwnerPtr;
};

// ---------------------------------------------------------------------------
// UOutpostEndingSubsystem
// ---------------------------------------------------------------------------

UOutpostEndingSubsystem* UOutpostEndingSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	if (const UGameInstance* GI = Cast<UGameInstance>(WorldContext))
	{
		return GI->GetSubsystem<UOutpostEndingSubsystem>();
	}
	if (const UWorld* World = WorldContext->GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UOutpostEndingSubsystem>();
		}
	}
	return nullptr;
}

void UOutpostEndingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Err;
	if (!OutpostEndingUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/ending_ui.json"), Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost ending ui: %s (using defaults)"), *Err);
	}
	OutpostEndingUiRules::RegisterLocalization(Config);
	OutpostEndingUiRules::LoadCreditsRows(FPaths::ProjectContentDir() / Config.CreditsFile, CreditsRows);
	CreditsLines.Reset();
	for (const FOutpostEndingCreditRow& Row : CreditsRows)
	{
		CreditsLines.Add(Row.bIsSpacer ? FString() : Row.Text);
	}
	Sequencer.CreditsTotalHeightPx = FMath::Max(1600.f, static_cast<float>(CreditsRows.Num()) * 40.f + 560.f);

	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostEndingSubsystem::OnWorldBeginTearDown);
	if (FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FOutpostEndingInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 1);
	}
}

void UOutpostEndingSubsystem::Deinitialize()
{
	ResumeDialogIfPausedForHorizon();
	ClearDialogFinishHook();
	ReleaseCastRoofOverrides();
	RestorePlayerCamera();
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
	LoadedSlideTextures.Reset();
	SlideBrushes.Reset();
	Super::Deinitialize();
}

void UOutpostEndingSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		ResumeDialogIfPausedForHorizon();
		ClearDialogFinishHook();
		ReleaseCastRoofOverrides();
		Sequencer.Reset();
		ActivePlayerKey.Empty();
		LastObservedDialogLineId = NAME_None;
		ActiveRoofSpeaker.Empty();
		ActiveRoofSubtitleText.Empty();
		bCastPlacedOnRoof = false;
		bCastFacingHorizon = false;
		bDismissedForCurrentRun = false;
		ActiveWorld.Reset();
		RestorePlayerCamera();
		RemoveWidget();
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
		{
			Menu->PopUiLayer(EOutpostUiLayer::EndingScreen);
		}
	}
}

bool UOutpostEndingSubsystem::IsTickable() const
{
	return !IsTemplate() && GetGameInstance() != nullptr;
}

TStatId UOutpostEndingSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostEndingSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostEndingSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

TSharedPtr<SWidget> UOutpostEndingSubsystem::GetFocusWidget() const
{
	return Widget;
}

FString UOutpostEndingSubsystem::GetFormattedPlaytime() const
{
	return OutpostQuestUiRules::FormatPlaytime(SavedPlaytimeSeconds);
}

void UOutpostEndingSubsystem::UpdateMeasuredCreditsHeight(float MeasuredHeightPx) const
{
	Sequencer.CreditsTotalHeightPx = FMath::Max(120.f, MeasuredHeightPx);
}

bool UOutpostEndingSubsystem::GetActiveRoofSubtitle(FString& OutSpeaker, FString& OutText) const
{
	// KO1-4: The server holds H9-12 during the single H9-11 horizon beat; never suppress live H9-12..H9-14 subtitles on clients.
	if (ActiveRoofSubtitleText.IsEmpty())
	{
		return false;
	}
	OutSpeaker = ActiveRoofSpeaker;
	OutText = ActiveRoofSubtitleText;
	return true;
}

const FSlateBrush* UOutpostEndingSubsystem::GetSlideBrush(int32 SlideIndex) const
{
	if (SlideBrushes.IsValidIndex(SlideIndex) && SlideBrushes[SlideIndex].GetResourceObject())
	{
		return &SlideBrushes[SlideIndex];
	}
	return nullptr;
}

void UOutpostEndingSubsystem::LoadSlideTextures()
{
	if (!SlideBrushes.IsEmpty()) { return; }
	UWorld* World = GetTickableGameObjectWorld();
	if (World && World->GetNetMode() == NM_DedicatedServer) { return; }

	SlideBrushes.SetNum(Config.CreditSlides.Num());
	for (int32 i = 0; i < Config.CreditSlides.Num(); ++i)
	{
		const FOutpostEndingSlideDef& Sl = Config.CreditSlides[i];
		FString FullPath = FPaths::ProjectContentDir() / Sl.ImagePath;
		if (!IFileManager::Get().FileExists(*FullPath) && !Sl.FallbackPath.IsEmpty())
		{
			FullPath = FPaths::ProjectContentDir() / Sl.FallbackPath;
		}
		if (IFileManager::Get().FileExists(*FullPath))
		{
			if (UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FullPath))
			{
				Tex->SRGB = true;
				Tex->UpdateResource();
				LoadedSlideTextures.Add(Tex);
				SlideBrushes[i].DrawAs = ESlateBrushDrawType::Image;
				SlideBrushes[i].SetResourceObject(Tex);
				SlideBrushes[i].SetImageSize(FVector2f(static_cast<float>(Tex->GetSizeX()), static_cast<float>(Tex->GetSizeY())));
			}
		}
	}
}

void UOutpostEndingSubsystem::EnsureWidgetAttached()
{
	if (Widget.IsValid() || !FSlateApplication::IsInitialized()) { return; }
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	UGameViewportClient* VP = World->GetGameViewport();
	if (!VP) { return; }
	LoadSlideTextures();
	Widget = SNew(SOutpostEndingWidget).Owner(this);
	VP->AddViewportWidgetContent(Widget.ToSharedRef(), 42);
	AttachedViewport = VP;
}

void UOutpostEndingSubsystem::RemoveWidget()
{
	if (!Widget.IsValid()) { return; }
	if (UGameViewportClient* VP = AttachedViewport.Get())
	{
		VP->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	AttachedViewport.Reset();
	Widget.Reset();
}

UWorld* UOutpostEndingSubsystem::GetEndingWorld() const
{
	if (UWorld* W = ActiveWorld.Get())
	{
		return W;
	}
	return GetTickableGameObjectWorld();
}

void UOutpostEndingSubsystem::PositionCastOnRoof(bool bFaceHorizon)
{
	UWorld* World = GetEndingWorld();
	if (!World || !World->IsGameWorld()) { return; }

	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	APawn* LocalPawn = PC ? PC->GetPawn() : nullptr;

	for (const FOutpostEndingCastDef& Def : Config.Cast)
	{
		const float TargetYaw = bFaceHorizon ? Def.EndYaw : Def.Yaw;
		if (Def.Name.Equals(TEXT("Spare"), ESearchCase::IgnoreCase))
		{
			if (LocalPawn)
			{
				float HalfHeight = 90.f;
				if (const ACharacter* Char = Cast<ACharacter>(LocalPawn))
				{
					if (const UCapsuleComponent* Cap = Char->GetCapsuleComponent())
					{
						HalfHeight = Cap->GetScaledCapsuleHalfHeight();
					}
				}
				LocalPawn->SetActorLocationAndRotation(
					FVector(Def.X, Def.Y, Def.Z + HalfHeight),
					FRotator(0.f, TargetYaw, 0.f),
					false,
					nullptr,
					ETeleportType::TeleportPhysics);
			}
			continue;
		}

		for (TActorIterator<AOutpostNpc> It(World); It; ++It)
		{
			AOutpostNpc* Npc = *It;
			if (!Npc || !Npc->IsAlive()) { continue; }
			if (Npc->GetNpcId().ToString().Equals(Def.Name, ESearchCase::IgnoreCase))
			{
				Npc->SetQuestOverridePose(true, FVector(Def.X, Def.Y, Def.Z), TargetYaw, EOutpostNpcActivity::Guarding);
				Npc->SetActorRotation(FRotator(0.f, TargetYaw, 0.f));
				PlacedCastNpcs.AddUnique(Npc);
				break;
			}
		}
	}
	bCastPlacedOnRoof = true;
	bCastFacingHorizon = bFaceHorizon;
}

void UOutpostEndingSubsystem::ReleaseCastRoofOverrides()
{
	for (const TWeakObjectPtr<AOutpostNpc>& NpcPtr : PlacedCastNpcs)
	{
		if (AOutpostNpc* Npc = NpcPtr.Get())
		{
			Npc->SetQuestOverridePose(false);
		}
	}
	PlacedCastNpcs.Reset();
	bCastPlacedOnRoof = false;
	bCastFacingHorizon = false;
}

void UOutpostEndingSubsystem::EnsureDialogFinishHook(UWorld* World)
{
	UOutpostDialogSubsystem* Dialog = World ? UOutpostDialogSubsystem::Find(World) : nullptr;
	if (HookedDialogSubsystem.Get() == Dialog)
	{
		return;
	}
	ClearDialogFinishHook();
	if (Dialog)
	{
		HookedDialogSubsystem = Dialog;
		PlayerDialogFinishedHandle = Dialog->OnPlayerLineFinished().AddUObject(this, &UOutpostEndingSubsystem::HandlePlayerDialogLineFinished);
	}
}

void UOutpostEndingSubsystem::ClearDialogFinishHook()
{
	if (UOutpostDialogSubsystem* Old = HookedDialogSubsystem.Get())
	{
		if (PlayerDialogFinishedHandle.IsValid())
		{
			Old->OnPlayerLineFinished().Remove(PlayerDialogFinishedHandle);
		}
	}
	PlayerDialogFinishedHandle.Reset();
	HookedDialogSubsystem.Reset();
}

void UOutpostEndingSubsystem::HandlePlayerDialogLineFinished(const FString& PlayerKey, FName LineId, bool bWasSkipped)
{
	(void)bWasSkipped;
	if (!ActivePlayerKey.IsEmpty() && !PlayerKey.Equals(ActivePlayerKey, ESearchCase::CaseSensitive))
	{
		return;
	}
	const FName TriggerLine = Config.AfterLine.IsEmpty() ? FName(TEXT("H9-11")) : FName(*Config.AfterLine);
	if (LineId == TriggerLine && Sequencer.Phase == EOutpostEndingPhase::RoofScene && !Sequencer.bH911Passed)
	{
		// KO1-4: Server already runs the single H9-11 postFinishHoldSeconds pause & beacon cues; never double-pause Dialog here.
		NotifyH911Completed();
	}
}

void UOutpostEndingSubsystem::ResumeDialogIfPausedForHorizon()
{
	if (!bPausedDialogForHorizon) { return; }
	bPausedDialogForHorizon = false;
	if (UOutpostDialogSubsystem* Dialog = HookedDialogSubsystem.Get(); Dialog && !ActivePlayerKey.IsEmpty())
	{
		Dialog->SetPlayerConversationPaused(ActivePlayerKey, false);
	}
	else if (UWorld* World = GetTickableGameObjectWorld())
	{
		if (UOutpostDialogSubsystem* D = UOutpostDialogSubsystem::Find(World); D && !ActivePlayerKey.IsEmpty())
		{
			D->SetPlayerConversationPaused(ActivePlayerKey, false);
		}
	}
}

void UOutpostEndingSubsystem::AcknowledgeEndingSeenOnQuestSubsystem()
{
	if (ActivePlayerKey.IsEmpty())
	{
		if (UWorld* World = GetEndingWorld())
		{
			if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
			{
				ActivePlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
			}
		}
	}
	if (ActivePlayerKey.IsEmpty()) { return; }
	if (UWorld* World = GetEndingWorld())
	{
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
		{
			QuestSys->MarkEndingSeenForPlayer(ActivePlayerKey);
		}
	}
}

void UOutpostEndingSubsystem::BeginRoofEnding(double PlaytimeSeconds, int32 CompletedQuests, int32 CompletedSideQuests, int32 TotalSideQuests)
{
	SavedPlaytimeSeconds = PlaytimeSeconds;
	SavedCompletedQuests = FMath::Max(0, CompletedQuests);
	SavedCompletedSideQuests = FMath::Max(0, CompletedSideQuests);
	SavedTotalSideQuests = FMath::Max(0, TotalSideQuests);

	if (UOutpostInventoryUiSubsystem* Inv = UOutpostInventoryUiSubsystem::Get(GetGameInstance())) { Inv->CloseAllWindows(); }
	if (UOutpostQuestUiSubsystem* Q = UOutpostQuestUiSubsystem::Get(GetGameInstance())) { Q->CloseQuestbook(); }
	if (UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(GetGameInstance())) { Bench->CloseBench(); }
	if (UOutpostConversationSubsystem* Conv = UOutpostConversationSubsystem::Get(GetGameInstance()); Conv && Conv->IsConversationActive())
	{
		Conv->AbortConversation(TEXT("RoofEndingStarted"));
	}

	const UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance());
	const bool bStill = Settings && Settings->IsReducedMotionEnabled();
	Sequencer.StartRoofScene(bStill, Config);

	// Place Spare + Config.Cast NPCs on their Post Relief roof positions (Z = 2400) facing talk Yaw.
	PositionCastOnRoof(false);

	EnsureWidgetAttached();
	if (Widget.IsValid()) { Widget->SetVisibility(EVisibility::Visible); }
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
	{
		Menu->PushUiLayer(EOutpostUiLayer::EndingScreen);
	}
	UpdateEndingCamera(true);
}

void UOutpostEndingSubsystem::BeginEndingFromCampaignComplete(double PlaytimeSeconds, int32 CompletedQuests, int32 CompletedSideQuests, int32 TotalSideQuests)
{
	SavedPlaytimeSeconds = PlaytimeSeconds;
	SavedCompletedQuests = FMath::Max(0, CompletedQuests);
	SavedCompletedSideQuests = FMath::Max(0, CompletedSideQuests);
	SavedTotalSideQuests = FMath::Max(0, TotalSideQuests);

	if (UOutpostInventoryUiSubsystem* Inv = UOutpostInventoryUiSubsystem::Get(GetGameInstance())) { Inv->CloseAllWindows(); }
	if (UOutpostQuestUiSubsystem* Q = UOutpostQuestUiSubsystem::Get(GetGameInstance())) { Q->CloseQuestbook(); }
	if (UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(GetGameInstance())) { Bench->CloseBench(); }
	if (UOutpostConversationSubsystem* Conv = UOutpostConversationSubsystem::Get(GetGameInstance()); Conv && Conv->IsConversationActive())
	{
		Conv->AbortConversation(TEXT("CampaignEndingUnlocked"));
	}
	ResumeDialogIfPausedForHorizon();

	if (!bCastPlacedOnRoof)
	{
		PositionCastOnRoof(true);
	}
	else if (!bCastFacingHorizon)
	{
		PositionCastOnRoof(true);
	}

	// Authoritative completion (H9-14 finished or UOutpostQuestSubsystem 90 s failsafe):
	// ensure all 3 horizon switches & rings are lit and transition cleanly into TitleCard (412 -> 411).
	TArray<FName> NewSw;
	TArray<int32> NewRings;
	Sequencer.NotifyCampaignEndingUnlocked(Config, NewSw, NewRings);
	ProcessTriggeredEvents(NewSw, NewRings);

	EnsureWidgetAttached();
	if (Widget.IsValid()) { Widget->SetVisibility(EVisibility::Visible); }
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
	{
		Menu->PushUiLayer(EOutpostUiLayer::EndingScreen);
	}
	UpdateEndingCamera(true);
}

void UOutpostEndingSubsystem::NotifyH911Completed()
{
	const bool bWasPassed = Sequencer.bH911Passed;
	Sequencer.NotifyH911Completed();
	if (!bWasPassed && Sequencer.Phase == EOutpostEndingPhase::RoofScene)
	{
		// Turn the entire roof cast south (EndYaw = 90°) toward the distant horizon lights.
		PositionCastOnRoof(true);
	}
}

void UOutpostEndingSubsystem::SyncLiveDialogAndQuest(UWorld* World, const FString& OverridePlayerKey)
{
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	ActiveWorld = World;
	EnsureDialogFinishHook(World);

	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	const FString PlayerKey = !OverridePlayerKey.IsEmpty()
		? OverridePlayerKey
		: (PC ? UOutpostQuestSubsystem::ResolvePlayerKey(PC) : FString());
	if (PlayerKey.IsEmpty())
	{
		return;
	}
	ActivePlayerKey = PlayerKey;

	const AOutpostQuestState* QuestState = AOutpostQuestState::Find(World);
	const FOutpostReplicatedQuestSummary* LocalSummary = QuestState ? QuestState->FindPlayerSummary(PlayerKey) : nullptr;
	const double PlaytimeSec = LocalSummary ? static_cast<double>(LocalSummary->PlaytimeSeconds) : SavedPlaytimeSeconds;
	const int32 DoneQuests = LocalSummary ? LocalSummary->CompletedQuestCount : SavedCompletedQuests;
	const int32 DoneSideQuests = LocalSummary ? LocalSummary->CompletedSideQuestCount : SavedCompletedSideQuests;
	const int32 TotalSideQuests = LocalSummary ? LocalSummary->TotalSideQuestCount : SavedTotalSideQuests;

	// If quest progress was reset (e.g. new run / outpost.QuestReset), allow ending to trigger again.
	if (LocalSummary && !LocalSummary->bCampaignEnded && !LocalSummary->bEndingSeen)
	{
		bDismissedForCurrentRun = false;
	}

	// Read local player's active personal dialog line (standalone/server channel or replicated LocalSummary.ActiveDialog).
	FName ActiveLineId = NAME_None;
	uint32 ActiveLineSerial = 0;
	FString ActiveSpeaker;
	FString ActiveTextEn;
	FString ActiveTextDe;
	const double ServerNow = World->GetGameState() ? World->GetGameState()->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	if (Dialog)
	{
		FOutpostDialogActiveSubtitle ActiveSub;
		if (Dialog->GetCurrentSubtitleForPlayer(PlayerKey, ActiveSub) && ActiveSub.IsActive() && !ActiveSub.bCallout)
		{
			ActiveLineId = ActiveSub.LineId;
			ActiveLineSerial = ActiveSub.Serial;
			ActiveSpeaker = ActiveSub.Speaker;
			ActiveTextEn = ActiveSub.TextEn;
			ActiveTextDe = ActiveSub.TextDe;
		}
	}
	if (ActiveLineId.IsNone() && LocalSummary && !LocalSummary->ActiveDialog.LineId.IsNone())
	{
		// KO1-N11: SafeConversation lines (H9-07..H9-14) remain visible until the server explicitly advances or clears them.
		if (LocalSummary->ActiveDialog.bIsSafeConversation
			|| LocalSummary->ActiveDialog.ServerEndTimeSeconds <= 0.0
			|| LocalSummary->ActiveDialog.ServerEndTimeSeconds > ServerNow + 0.05)
		{
			ActiveLineId = LocalSummary->ActiveDialog.LineId;
			ActiveLineSerial = LocalSummary->ActiveDialog.Serial;
			ActiveSpeaker = LocalSummary->ActiveDialog.Speaker;
			ActiveTextEn = LocalSummary->ActiveDialog.TextEn;
			ActiveTextDe = LocalSummary->ActiveDialog.TextDe;
		}
	}

	ActiveRoofLineId = ActiveLineId;
	ActiveRoofLineSerial = ActiveLineSerial;
	const FString LangCode = UOutpostDialogSubsystem::GetActiveLanguageCode();
	ActiveRoofSpeaker = ActiveSpeaker;
	ActiveRoofSubtitleText = ActiveLineId.IsNone()
		? FString()
		: OutpostDialogRules::SelectLocalizedText(ActiveTextEn, ActiveTextDe, LangCode);

	// 1. Start live roof scene at H9-07 (or H9-08..H9-11 if jumped in mid-sequence), NOT waiting for H9-14!
	const FString LineStr = ActiveLineId.ToString();
	const bool bIsRoofIntroLine = (LineStr == TEXT("H9-07") || LineStr == TEXT("H9-08") || LineStr == TEXT("H9-09")
		|| LineStr == TEXT("H9-10") || LineStr == TEXT("H9-11"));
	const bool bIsPostH911Line = (LineStr == TEXT("H9-12") || LineStr == TEXT("H9-13") || LineStr == TEXT("H9-14"));

	if (Sequencer.Phase == EOutpostEndingPhase::None && !bDismissedForCurrentRun)
	{
		if (bIsRoofIntroLine || bIsPostH911Line)
		{
			BeginRoofEnding(PlaytimeSec, DoneQuests, DoneSideQuests, TotalSideQuests);
		}
	}

	// 2. Mirror THIS player's authoritative horizon beacon state (KO1-N3: per-player so latecomers never see beacons before their own H9-11).
	const FName TriggerLine = Config.AfterLine.IsEmpty() ? FName(TEXT("H9-11")) : FName(*Config.AfterLine);
	if (Sequencer.Phase == EOutpostEndingPhase::RoofScene)
	{
		const bool bH911FinishedInDialog = Dialog && Dialog->HasLineFinishedForPlayer(PlayerKey, TriggerLine);
		const bool bTransitionedPastH911 = (LastObservedDialogLineId == TriggerLine && ActiveLineId != TriggerLine) || bIsPostH911Line;
		if (!Sequencer.bH911Passed && (bH911FinishedInDialog || bTransitionedPastH911))
		{
			NotifyH911Completed();
		}

		// Prefer THIS player's replicated EndingHorizon (falls back to global QuestState only when no per-player summary exists, e.g. minimal unit test).
		const FOutpostEndingHorizonState* PlayerHorizon = LocalSummary
			? &LocalSummary->EndingHorizon
			: (QuestState ? &QuestState->GetEndingHorizonState() : nullptr);
		if (PlayerHorizon)
		{
			if (PlayerHorizon->LitCount > 0 && !Sequencer.bH911Passed && !bIsRoofIntroLine)
			{
				NotifyH911Completed();
			}
			if (Sequencer.bH911Passed || (LocalSummary && PlayerHorizon->LitCount > 0))
			{
				TArray<FName> NewSw;
				TArray<int32> NewRings;
				Sequencer.SyncHorizonFromServer(*PlayerHorizon, ServerNow, Config, NewSw, NewRings);
				ProcessTriggeredEvents(NewSw, NewRings);
			}
			else if (QuestState)
			{
				// Still mark server authority active so the local fallback SwitchTimes clock stays off before H9-11.
				Sequencer.bUseServerHorizonAuthority = true;
			}
		}
	}

	// 3. Transition to TitleCard ONLY when authoritative quest state signals completion (H9-14 finished or Quest's single 90 s failsafe).
	if (LocalSummary && LocalSummary->bShouldShowEnding && !bDismissedForCurrentRun)
	{
		if (Sequencer.Phase == EOutpostEndingPhase::None || Sequencer.Phase == EOutpostEndingPhase::RoofScene)
		{
			BeginEndingFromCampaignComplete(PlaytimeSec, DoneQuests, DoneSideQuests, TotalSideQuests);
		}
	}

	LastObservedDialogLineId = ActiveLineId;
}

void UOutpostEndingSubsystem::ApplyHorizonSwitchToWorld(FName SwitchName)
{
	UWorld* World = GetEndingWorld();
	if (World && World->IsGameWorld())
	{
		if (AOutpostScene* Scene = AOutpostScene::FindScene(World))
		{
			Scene->ApplySwitchState(SwitchName, true);
		}
		const FString SwStr = SwitchName.ToString();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Actor = *It;
			if (!Actor) { continue; }
			if (Actor->ActorHasTag(SwitchName) || Actor->GetName().Contains(SwStr, ESearchCase::IgnoreCase))
			{
				Actor->SetActorHiddenInGame(false);
				Actor->SetActorTickEnabled(true);
				TArray<ULightComponent*> Lights;
				Actor->GetComponents<ULightComponent>(Lights);
				for (ULightComponent* L : Lights)
				{
					if (L) { L->SetVisibility(true); }
				}
			}
		}
	}
	OnHorizonSwitchActivated.Broadcast(SwitchName);
}

void UOutpostEndingSubsystem::ApplyApproachRingToWorld(int32 RingIndex)
{
	FName MatSlot = FName(*FString::Printf(TEXT("M_H9_Ring%d"), RingIndex + 1));
	FName LightName = FName(*FString::Printf(TEXT("Anflugring%d"), RingIndex + 1));
	for (const FOutpostEndingRingDelayDef& R : Config.RingDelays)
	{
		if (R.RingIndex == RingIndex)
		{
			if (!R.MaterialSlot.IsEmpty()) { MatSlot = FName(*R.MaterialSlot); }
			if (!R.LightName.IsEmpty()) { LightName = FName(*R.LightName); }
			break;
		}
	}

	if (UWorld* World = GetEndingWorld(); World && World->IsGameWorld())
	{
		const FString LightStr = LightName.ToString();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Actor = *It;
			if (!Actor) { continue; }
			if (Actor->ActorHasTag(LightName) || Actor->GetName().Contains(LightStr, ESearchCase::IgnoreCase))
			{
				Actor->SetActorHiddenInGame(false);
				TArray<ULightComponent*> Lights;
				Actor->GetComponents<ULightComponent>(Lights);
				for (ULightComponent* L : Lights)
				{
					if (L) { L->SetVisibility(true); }
				}
			}
			TArray<UMeshComponent*> Meshes;
			Actor->GetComponents<UMeshComponent>(Meshes);
			for (UMeshComponent* M : Meshes)
			{
				if (!M) { continue; }
				const int32 SlotIdx = M->GetMaterialIndex(MatSlot);
				if (SlotIdx != INDEX_NONE)
				{
					if (UMaterialInstanceDynamic* MID = M->CreateAndSetMaterialInstanceDynamic(SlotIdx))
					{
						MID->SetScalarParameterValue(FName(TEXT("Emission")), 1.f);
						MID->SetScalarParameterValue(FName(TEXT("EmissiveStrength")), 1.f);
					}
				}
			}
		}
	}
	OnApproachRingActivated.Broadcast(RingIndex, MatSlot, LightName);
}

void UOutpostEndingSubsystem::RestoreActivatedHorizonTargets()
{
	for (const FName Sw : Sequencer.ActivatedSwitches)
	{
		ApplyHorizonSwitchToWorld(Sw);
	}
	for (const int32 RingIdx : Sequencer.ActivatedRings)
	{
		ApplyApproachRingToWorld(RingIdx);
	}
}

void UOutpostEndingSubsystem::ProcessTriggeredEvents(const TArray<FName>& NewSwitches, const TArray<int32>& NewRings)
{
	for (const FName Sw : NewSwitches)
	{
		ApplyHorizonSwitchToWorld(Sw);
	}
	for (const int32 RingIdx : NewRings)
	{
		ApplyApproachRingToWorld(RingIdx);
	}
}

void UOutpostEndingSubsystem::UpdateEndingCamera(bool bInstant)
{
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || !World->IsGameWorld()) { return; }
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	if (!PC) { return; }

	if (!PreviousViewTarget.IsValid())
	{
		PreviousViewTarget = PC->GetViewTarget();
	}
	if (!EndingCamera.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACameraActor* Cam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
		if (Cam && Cam->GetCameraComponent())
		{
			Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		EndingCamera = Cam;
	}
	if (ACameraActor* Cam = EndingCamera.Get())
	{
		const UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance());
		const bool bStill = Settings && Settings->IsReducedMotionEnabled();
		FVector Eye = FVector(0.f, 2130.f, 2575.f);
		FVector Aim = FVector(-1050.f, 22130.f, 2820.f);
		float Hfov = 94.f;
		Sequencer.EvaluateRoofCamera(bStill, Config, Eye, Aim, Hfov);
		Cam->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
		if (UCameraComponent* Comp = Cam->GetCameraComponent())
		{
			Comp->SetFieldOfView(Hfov);
		}
		if (bInstant || PC->GetViewTarget() != Cam)
		{
			PC->SetViewTargetWithBlend(Cam, (bInstant || bStill) ? 0.f : 0.4f, VTBlend_Cubic);
		}
	}
}

void UOutpostEndingSubsystem::RestorePlayerCamera()
{
	UWorld* World = GetTickableGameObjectWorld();
	if (World && World->IsGameWorld())
	{
		if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
		{
			AActor* Target = PreviousViewTarget.IsValid() ? PreviousViewTarget.Get() : PC->GetPawn();
			if (Target)
			{
				PC->SetViewTargetWithBlend(Target, 0.25f, VTBlend_Cubic);
			}
		}
	}
	if (ACameraActor* Cam = EndingCamera.Get())
	{
		Cam->Destroy();
	}
	EndingCamera.Reset();
	PreviousViewTarget.Reset();
}

void UOutpostEndingSubsystem::SkipCurrentPhase()
{
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	if (Sequencer.Phase == EOutpostEndingPhase::RoofScene && !Sequencer.bEndingUnlocked)
	{
		// Finding 2 (a736475): Never shortcut RoofScene -> TitleCard before authoritative bShouldShowEnding!
		// If paused between H9-11 and H9-12 while horizon beacons light up, complete the beacon beat and resume H9-12.
		if (bPausedDialogForHorizon)
		{
			TArray<FName> NewSw;
			TArray<int32> NewRings;
			for (const FString& SwStr : Config.SwitchOrder)
			{
				const FName Sw(*SwStr);
				if (!Sw.IsNone() && !Sequencer.ActivatedSwitches.Contains(Sw))
				{
					Sequencer.ActivatedSwitches.Add(Sw);
					NewSw.Add(Sw);
				}
			}
			for (const FOutpostEndingRingDelayDef& R : Config.RingDelays)
			{
				if (!Sequencer.ActivatedRings.Contains(R.RingIndex))
				{
					Sequencer.ActivatedRings.Add(R.RingIndex);
					NewRings.Add(R.RingIndex);
				}
			}
			Sequencer.bAllHorizonTargetsActivated = Sequencer.AreAllHorizonTargetsActivated(Config);
			ProcessTriggeredEvents(NewSw, NewRings);
			if (bCastPlacedOnRoof && !bCastFacingHorizon)
			{
				PositionCastOnRoof(true);
			}
			ResumeDialogIfPausedForHorizon();
			return;
		}

		// Forward Esc/B strictly through the dialog system with ExpectedLineId/ExpectedSerial so skipping never hits the next line.
		const FName TriggerLine = Config.AfterLine.IsEmpty() ? FName(TEXT("H9-11")) : FName(*Config.AfterLine);
		const FName TargetLineId = !ActiveRoofLineId.IsNone() ? ActiveRoofLineId : (Sequencer.bH911Passed ? TriggerLine : NAME_None);
		const uint32 TargetSerial = !ActiveRoofLineId.IsNone() ? ActiveRoofLineSerial : 0;
		UWorld* World = GetEndingWorld();
		if (World && World->IsGameWorld())
		{
			APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
			const FString LocalPCKey = PC ? UOutpostQuestSubsystem::ResolvePlayerKey(PC) : FString();
			const bool bUseControllerRpc = PC && (ActivePlayerKey.IsEmpty() || ActivePlayerKey.Equals(LocalPCKey, ESearchCase::CaseSensitive));
			if (bUseControllerRpc)
			{
				if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
				{
					QuestCtrl->RequestSkipDialog(TargetLineId, TargetSerial);
					return;
				}
			}
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
			{
				if (!ActivePlayerKey.IsEmpty())
				{
					Dialog->SkipCurrentLineForPlayer(ActivePlayerKey, TargetLineId, TargetSerial);
				}
				else
				{
					Dialog->SkipCurrentLine();
				}
			}
		}
		return;
	}
	TArray<FName> NewSw;
	TArray<int32> NewRings;
	Sequencer.SkipCurrentPhase(Config, NewSw, NewRings);
	ProcessTriggeredEvents(NewSw, NewRings);
}

void UOutpostEndingSubsystem::ScrollCreditsManual(float DeltaPx)
{
	if (Sequencer.Phase != EOutpostEndingPhase::Credits) { return; }
	Sequencer.CreditsScrollPx = FMath::Clamp(Sequencer.CreditsScrollPx + DeltaPx, 0.f, Sequencer.CreditsTotalHeightPx);
}

void UOutpostEndingSubsystem::SelectFinalButton(int32 Index)
{
	Sequencer.SelectedFinalButton = FMath::Clamp(Index, 0, 2);
}

void UOutpostEndingSubsystem::ActivateSelectedFinalButton()
{
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	if (Sequencer.SelectedFinalButton == 0) { KeepPlaying(); }
	else if (Sequencer.SelectedFinalButton == 1) { ReplayCredits(); }
	else { ReturnToMainMenu(); }
}

void UOutpostEndingSubsystem::KeepPlaying()
{
	bDismissedForCurrentRun = true;
	ResumeDialogIfPausedForHorizon();
	ReleaseCastRoofOverrides();
	AcknowledgeEndingSeenOnQuestSubsystem();
	Sequencer.Phase = EOutpostEndingPhase::None;
	RestorePlayerCamera();
	if (Widget.IsValid()) { Widget->SetVisibility(EVisibility::Collapsed); }
	if (UWorld* World = GetTickableGameObjectWorld())
	{
		if (AOutpostPlayerController* OPC = Cast<AOutpostPlayerController>(GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr))
		{
			if (UOutpostQuestControllerComponent* QC = OPC->GetQuestControllerComponent())
			{
				QC->RequestAcknowledgeEndingSeen();
			}
		}
	}
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
	{
		Menu->PopUiLayer(EOutpostUiLayer::EndingScreen);
	}
	RestoreActivatedHorizonTargets();
	OnKeepPlayingChosen.Broadcast();
}

void UOutpostEndingSubsystem::ReplayCredits()
{
	Sequencer.StartCredits(Config);
}

void UOutpostEndingSubsystem::ReturnToMainMenu()
{
	bDismissedForCurrentRun = true;
	ResumeDialogIfPausedForHorizon();
	ReleaseCastRoofOverrides();
	AcknowledgeEndingSeenOnQuestSubsystem();
	Sequencer.Phase = EOutpostEndingPhase::None;
	RestorePlayerCamera();
	if (Widget.IsValid()) { Widget->SetVisibility(EVisibility::Collapsed); }
	if (UWorld* World = GetTickableGameObjectWorld())
	{
		if (AOutpostPlayerController* OPC = Cast<AOutpostPlayerController>(GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr))
		{
			if (UOutpostQuestControllerComponent* QC = OPC->GetQuestControllerComponent())
			{
				QC->RequestAcknowledgeEndingSeen();
			}
		}
	}
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
	{
		Menu->PopUiLayer(EOutpostUiLayer::EndingScreen);
		Menu->ReturnToMainMenuRequested();
	}
}

void UOutpostEndingSubsystem::Tick(float DeltaTime)
{
	if (UWorld* World = GetTickableGameObjectWorld())
	{
		SyncLiveDialogAndQuest(World);
	}
	if (Sequencer.Phase == EOutpostEndingPhase::None)
	{
		return;
	}
	const UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance());
	const bool bStill = Settings && Settings->IsReducedMotionEnabled();

	TArray<FName> NewSw;
	TArray<int32> NewRings;
	Sequencer.Tick(DeltaTime, bStill, Config, NewSw, NewRings);
	ProcessTriggeredEvents(NewSw, NewRings);

	if (bPausedDialogForHorizon && Sequencer.AreAllHorizonTargetsActivated(Config))
	{
		ResumeDialogIfPausedForHorizon();
	}

	if (Sequencer.Phase == EOutpostEndingPhase::RoofScene)
	{
		UpdateEndingCamera(false);
	}
}
