#include "OutpostMenu.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Layout/Clipping.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostGraybox.h"
#include "OutpostAudio.h"
#include "OutpostCompanionDrone.h"
#include "OutpostConversationUi.h"
#include "OutpostDeathUi.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostEndingUi.h"
#include "OutpostGameMode.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostInventoryUi.h"
#include "OutpostLift.h"
#include "OutpostQuality.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostQuestUi.h"
#include "OutpostSave.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

static TAutoConsoleVariable<int32> CVarStartInMenu(
	TEXT("outpost.StartInMenu"),
	1,
	TEXT("1: opens the main menu on game start (ignored with autopilot, commandlets or dedicated server)"));

namespace
{
	const FString MenuLocalizationNamespace = TEXT("Outpost.Menu");

	constexpr float AnalogDeadzone = 0.58f;
	constexpr double AnalogFirstRepeatSec = 0.38;
	constexpr double AnalogHoldRepeatSec = 0.13;
	constexpr double BindArmDelaySec = 0.25;

	enum class EMenuNavDir : uint8
	{
		None,
		Up,
		Down,
		Left,
		Right,
	};

	enum class EMenuFocusZone : uint8
	{
		LeftList,
		ConfirmInline,
		RightPanel,
	};

	enum class EMenuConfirmKind : uint8
	{
		None,
		NewGame,
		Unstuck,
		MainMenu,
		QuitGame,
		QuitMain,
	};

	enum class EMenuSettingControlType : uint8
	{
		Choice,
		Toggle,
		Slider,
	};

	struct FMenuSettingRow
	{
		FName Id = NAME_None;
		FString Label;
		FString Hint;
		EMenuSettingControlType Type = EMenuSettingControlType::Choice;
		FString ValueText;
		bool bBoolValue = false;
		int32 IntValue = 0;
		int32 MinValue = 0;
		int32 MaxValue = 100;
		int32 StepValue = 5;
		FString UnitSuffix;
	};

	struct FMenuSpark
	{
		float X = 0.f;
		float Y = 0.f;
		float SpeedY = 30.f;
		float Size = 2.f;
		float Phase = 0.f;
	};

	bool IsControllerChordModifier(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_LeftThumbstick;
	}

	bool IsBindableKeyboardOrMouseKey(const FKey& Key)
	{
		if (!Key.IsValid() || Key.IsGamepadKey())
		{
			return false;
		}
		if (Key == EKeys::Escape || Key == EKeys::MouseX || Key == EKeys::MouseY || Key == EKeys::Mouse2D)
		{
			return false;
		}
		return !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D();
	}

	bool IsBindableGamepadKey(const FKey& Key)
	{
		if (!Key.IsValid() || !Key.IsGamepadKey())
		{
			return false;
		}
		if (Key == EKeys::Gamepad_Special_Right)
		{
			return false;
		}
		return !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D();
	}

	void CmdOpenMainMenu(const TArray<FString>&, UWorld* World)
	{
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
		{
			Menu->OpenMainMenu();
		}
	}

	void CmdOpenEscapeMenu(const TArray<FString>&, UWorld* World)
	{
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
		{
			Menu->OpenEscapeMenu();
		}
	}

	void CmdCloseMenu(const TArray<FString>&, UWorld* World)
	{
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
		{
			Menu->CloseMenu();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandOpenMainMenu(
		TEXT("outpost.OpenMainMenu"),
		TEXT("Opens the Down Comes Heaven main menu overlay"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdOpenMainMenu));

	FAutoConsoleCommandWithWorldAndArgs CommandOpenEscapeMenu(
		TEXT("outpost.OpenEscapeMenu"),
		TEXT("Opens the online escape menu overlay (game keeps running)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdOpenEscapeMenu));

	FAutoConsoleCommandWithWorldAndArgs CommandCloseMenu(
		TEXT("outpost.CloseMenu"),
		TEXT("Closes the currently active menu overlay"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdCloseMenu));
}

void FOutpostDogTagPendulum::Initialize(const FOutpostPendulumConfig& Config)
{
	CollisionOffset = Config.CollisionOffset;
	CollisionRestitution = Config.CollisionRestitution;
	TimeSeconds = 0.f;

	auto CopyTag = [](FOutpostDogTagState& Dst, const FOutpostPendulumTagConfig& Src)
	{
		Dst.AnchorX = Src.AnchorX;
		Dst.AnchorY = Src.AnchorY;
		Dst.ChainLength = Src.ChainLength;
		Dst.RestChainAngle = Src.RestChainAngle;
		Dst.RestTagAngle = Src.RestTagAngle;
		Dst.FreqScale = Src.FreqScale;
		Dst.ChainAngle = Src.RestChainAngle;
		Dst.TagAngle = Src.RestTagAngle;
		Dst.ChainVel = 0.f;
		Dst.TagVel = 0.f;
		Dst.SpinAngle = 0.f;
		Dst.SpinVel = 0.f;
	};
	CopyTag(Tags[0], Config.TagA);
	CopyTag(Tags[1], Config.TagB);
}

void FOutpostDogTagPendulum::ResetToRest()
{
	for (FOutpostDogTagState& T : Tags)
	{
		T.ChainAngle = T.RestChainAngle;
		T.TagAngle = T.RestTagAngle;
		T.ChainVel = 0.f;
		T.TagVel = 0.f;
		T.SpinAngle = 0.f;
		T.SpinVel = 0.f;
	}
}

void FOutpostDogTagPendulum::Step(float DeltaSeconds, bool bReducedMotion)
{
	if (bReducedMotion)
	{
		return;
	}
	const float Dt = FMath::Clamp(DeltaSeconds, 0.f, 0.06f);
	if (Dt <= 0.f)
	{
		return;
	}

	TimeSeconds += Dt;
	const float Wind =
		FMath::Sin(TimeSeconds * 0.9f) * 0.55f
		+ FMath::Sin(TimeSeconds * 2.3f + 1.f) * 0.25f
		+ (FMath::Sin(TimeSeconds * 0.31f) > 0.82f ? 1.1f : 0.f);

	for (FOutpostDogTagState& T : Tags)
	{
		const float ChainDiff = T.ChainAngle - T.RestChainAngle;
		const float TagDiff = T.TagAngle - T.RestTagAngle;
		T.ChainVel += (-ChainDiff * 17.f * T.FreqScale - T.ChainVel * 0.9f + Wind * 1.7f) * Dt;
		T.TagVel += (-TagDiff * 30.f * T.FreqScale + ChainDiff * 16.f - T.TagVel * 0.8f + Wind * 1.5f) * Dt;
		T.SpinVel += (-T.SpinAngle * 9.f - T.SpinVel * 0.7f + FMath::Sin(TimeSeconds * 1.3f + T.FreqScale * 9.f) * 2.6f + T.ChainVel * 1.8f) * Dt;

		T.ChainAngle += T.ChainVel * Dt;
		T.TagAngle += T.TagVel * Dt;
		T.SpinAngle += T.SpinVel * Dt;
	}

	// Front tag collides against rear tag instead of passing through it (matches marken.js).
	const float Overlap = Tags[0].TagAngle - Tags[1].TagAngle - CollisionOffset;
	if (Overlap < 0.f)
	{
		const float RelVel = Tags[0].TagVel - Tags[1].TagVel;
		if (RelVel < 0.f)
		{
			Tags[0].TagVel -= RelVel * CollisionRestitution;
			Tags[1].TagVel += RelVel * CollisionRestitution;
		}
		Tags[0].TagAngle -= Overlap * 0.5f;
		Tags[1].TagAngle += Overlap * 0.5f;
	}
}

void FOutpostDogTagPendulum::NudgeByPointerDeltaX(float DeltaLocalX, bool bReducedMotion)
{
	if (bReducedMotion)
	{
		return;
	}
	const float Clamped = FMath::Clamp(DeltaLocalX, -26.f, 26.f);
	for (FOutpostDogTagState& T : Tags)
	{
		T.ChainVel -= Clamped * 0.03f;
		T.TagVel -= Clamped * 0.05f;
	}
}

namespace OutpostMenuRules
{
	FOutpostSessionOverlayModel BuildSessionOverlayModel(
		EOutpostSessionState SessionState,
		float ReconnectSecondsRemaining,
		const FText& StatusNotice)
	{
		FOutpostSessionOverlayModel Model;
		Model.ReconnectSecondsRemaining = FMath::Max(0, FMath::CeilToInt(ReconnectSecondsRemaining));
		const float Window = FMath::Max(1.f, UOutpostSessionSubsystem::DefaultReconnectWindowSeconds);
		Model.ReconnectProgress = FMath::Clamp(1.f - (FMath::Max(0.f, ReconnectSecondsRemaining) / Window), 0.f, 1.f);

		switch (SessionState)
		{
		case EOutpostSessionState::SearchingServer:
			Model.bShowSearchingInline = true;
			Model.bShowCancelButton = true;
			Model.HeadlineText = StatusNotice.IsEmpty()
				? GetLocalizedText(TEXT("SessionSearchingFallback"), TEXT("Checking server...")).ToString()
				: StatusNotice.ToString();
			Model.DetailText = GetLocalizedText(TEXT("SessionSearchingHint"), TEXT("Starts solo offline if no server responds.")).ToString();
			break;

		case EOutpostSessionState::Reconnecting:
			Model.bShowConnectionOverlay = true;
			Model.bShowCancelButton = true;
			Model.HeadlineText = StatusNotice.IsEmpty()
				? GetLocalizedText(TEXT("SessionReconnectFallback"), TEXT("Connection lost. Reconnecting...")).ToString()
				: StatusNotice.ToString();
			Model.DetailText = FText::Format(
				GetLocalizedText(TEXT("SessionReconnectCountdown"), TEXT("Offline play offered in {0} s.")),
				FText::AsNumber(FMath::Max(1, Model.ReconnectSecondsRemaining))).ToString();
			break;

		case EOutpostSessionState::ReconnectTimedOut:
			Model.bShowConnectionOverlay = true;
			Model.bShowPlayOfflineButton = true;
			Model.bShowMainMenuButton = true;
			Model.ReconnectSecondsRemaining = 0;
			Model.ReconnectProgress = 1.f;
			Model.HeadlineText = StatusNotice.IsEmpty()
				? GetLocalizedText(TEXT("SessionReconnectTimedOutFallback"), TEXT("Server unreachable. Continue offline?")).ToString()
				: StatusNotice.ToString();
			break;

		case EOutpostSessionState::PlayingOnline:
		case EOutpostSessionState::PlayingOffline:
			Model.bShouldCloseMenu = true;
			break;

		case EOutpostSessionState::Idle:
		default:
			if (!StatusNotice.IsEmpty())
			{
				Model.DetailText = StatusNotice.ToString();
			}
			break;
		}
		return Model;
	}

	EOutpostMenuScreen ResolveDesiredScreenAfterWorldLoad(
		EOutpostSessionState SessionState,
		bool bAutoOpenMainMenuAllowed)
	{
		switch (SessionState)
		{
		case EOutpostSessionState::PlayingOnline:
		case EOutpostSessionState::PlayingOffline:
			return EOutpostMenuScreen::Closed;

		case EOutpostSessionState::Reconnecting:
		case EOutpostSessionState::ReconnectTimedOut:
			return EOutpostMenuScreen::ConnectionOverlay;

		case EOutpostSessionState::SearchingServer:
			return EOutpostMenuScreen::MainMenu;

		case EOutpostSessionState::Idle:
		default:
			return bAutoOpenMainMenuAllowed ? EOutpostMenuScreen::MainMenu : EOutpostMenuScreen::Closed;
		}
	}

	bool ShouldPauseSimulationInMenu(
		ENetMode NetMode,
		EOutpostMenuScreen Screen,
		EOutpostSessionState SessionState,
		bool bInitialCheckDone,
		bool bAutoOpenMainMenuAllowed)
	{
		// Multiplayer (dedicated server, listen server, network client) must NEVER pause!
		if (NetMode != NM_Standalone)
		{
			return false;
		}
		if (Screen == EOutpostMenuScreen::MainMenu)
		{
			return true;
		}
		if (Screen == EOutpostMenuScreen::ConnectionOverlay
			&& SessionState == EOutpostSessionState::SearchingServer)
		{
			return true;
		}
		if (!bInitialCheckDone)
		{
			return ResolveDesiredScreenAfterWorldLoad(SessionState, bAutoOpenMainMenuAllowed) == EOutpostMenuScreen::MainMenu;
		}
		return false;
	}

	bool LoadConfigFromFile(const FString& FilePath, FOutpostMenuConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Cannot read menu config file '%s'"), *FilePath);
			}
			return false;
		}
		FOutpostMenuConfig Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, true, &Reason))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Invalid menu config '%s': %s"), *FilePath, *Reason.ToString());
			}
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void ParseCreditsText(const FString& RawText, TArray<FOutpostCreditsSection>& OutSections)
	{
		OutSections.Reset();
		TArray<FString> Lines;
		RawText.ParseIntoArrayLines(Lines, false);

		FOutpostCreditsSection* ActiveSection = nullptr;
		for (FString Line : Lines)
		{
			Line.TrimStartAndEndInline();
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#")))
			{
				continue;
			}
			if (Line.StartsWith(TEXT("[")) && Line.EndsWith(TEXT("]")) && Line.Len() >= 3)
			{
				FOutpostCreditsSection& Sec = OutSections.AddDefaulted_GetRef();
				Sec.Title = Line.Mid(1, Line.Len() - 2).TrimStartAndEnd();
				ActiveSection = &Sec;
				continue;
			}
			if (!ActiveSection)
			{
				FOutpostCreditsSection& Sec = OutSections.AddDefaulted_GetRef();
				Sec.Title = TEXT("Credits");
				ActiveSection = &Sec;
			}
			int32 ColonIdx = INDEX_NONE;
			if (Line.FindChar(TEXT(':'), ColonIdx) && ColonIdx > 0)
			{
				FOutpostCreditsEntry Entry;
				Entry.Label = Line.Left(ColonIdx).TrimStartAndEnd();
				Entry.Value = Line.Mid(ColonIdx + 1).TrimStartAndEnd();
				ActiveSection->Entries.Add(MoveTemp(Entry));
			}
			else
			{
				FOutpostCreditsEntry Entry;
				Entry.Value = Line;
				ActiveSection->Entries.Add(MoveTemp(Entry));
			}
		}
	}

	bool LoadCreditsFromFile(const FString& FilePath, TArray<FOutpostCreditsSection>& OutSections, FString* OutError)
	{
		FString RawText;
		if (!FFileHelper::LoadFileToString(RawText, *FilePath))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Cannot read credits file '%s'"), *FilePath);
			}
			return false;
		}
		ParseCreditsText(RawText, OutSections);
		return !OutSections.IsEmpty();
	}

	void RegisterLocalization(const FOutpostMenuConfig& Config)
	{
		if (Config.Localization.IsEmpty())
		{
			return;
		}
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostMenuLocEntry& Entry : Config.Localization)
		{
			if (Entry.Key.IsEmpty() || Entry.En.IsEmpty())
			{
				continue;
			}
			FPolyglotTextData Data(ELocalizedTextSourceCategory::Game, MenuLocalizationNamespace, Entry.Key, Entry.En, TEXT("en"));
			if (!Entry.De.IsEmpty())
			{
				Data.AddLocalizedString(TEXT("de"), Entry.De);
			}
			Entries.Add(MoveTemp(Data));
		}
		if (!Entries.IsEmpty())
		{
			FTextLocalizationManager::Get().RegisterPolyglotTextData(Entries, true);
		}
	}

	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish)
	{
		FText Found;
		if (!Key.IsEmpty() && FText::FindTextInLiveTable_Advanced(FTextKey(MenuLocalizationNamespace), FTextKey(Key), Found))
		{
			return Found;
		}
		return FText::FromString(FallbackEnglish);
	}

	void BuildMainMenuActions(bool bHasExistingSave, TArray<FName>& OutActionIds, TArray<FString>& OutLabels)
	{
		OutActionIds.Reset();
		OutLabels.Reset();
		if (bHasExistingSave)
		{
			OutActionIds.Add(FName(TEXT("Play")));
			OutLabels.Add(GetLocalizedText(TEXT("Continue"), TEXT("Continue")).ToString());
			OutActionIds.Add(FName(TEXT("NewGame")));
			OutLabels.Add(GetLocalizedText(TEXT("NewGame"), TEXT("New game")).ToString());
		}
		else
		{
			OutActionIds.Add(FName(TEXT("Play")));
			OutLabels.Add(GetLocalizedText(TEXT("Play"), TEXT("Play")).ToString());
		}
		OutActionIds.Add(FName(TEXT("Settings")));
		OutLabels.Add(GetLocalizedText(TEXT("Settings"), TEXT("Settings")).ToString());
		OutActionIds.Add(FName(TEXT("Credits")));
		OutLabels.Add(GetLocalizedText(TEXT("Credits"), TEXT("Credits")).ToString());
		OutActionIds.Add(FName(TEXT("Quit")));
		OutLabels.Add(GetLocalizedText(TEXT("Quit"), TEXT("Quit")).ToString());
	}

	FOutpostMenuLayoutMetrics ComputeLayoutMetrics(const FVector2f& ViewportSize, const FOutpostMenuConfig& Config)
	{
		FOutpostMenuLayoutMetrics M;
		M.Viewport = FVector2f(FMath::Max(640.f, ViewportSize.X), FMath::Max(360.f, ViewportSize.Y));

		const float RefW = FMath::Max(320.f, Config.ReferenceWidth);
		const float RefH = FMath::Max(180.f, Config.ReferenceHeight);
		const float ScaleY = M.Viewport.Y / RefH;
		const float ScaleX = M.Viewport.X / RefW;
		const float Scale = FMath::Min(ScaleY, ScaleX);

		// Center the 16:9 UI composition softly on 21:9 ultrawide monitors while keeping painted art full-bleed.
		const float ContentW = RefW * Scale;
		const float ExtraW = FMath::Max(0.f, M.Viewport.X - ContentW);
		const float SideInset = ExtraW * 0.35f;

		M.Scale = Scale;
		M.SideInset = SideInset;
		M.SafeMargin = 24.f * Scale;

		const FOutpostMenuLayoutConfig& L = Config.Layout;
		M.TitleRect = {
			SideInset + L.TitleLeft * Scale,
			L.TitleTop * Scale,
			L.TitleWidth * Scale,
			L.TitleHeight * Scale
		};
		M.TagsRect = {
			SideInset + L.TagsLeft * Scale,
			L.TagsTop * Scale,
			L.TagsWidth * Scale,
			L.TagsHeight * Scale
		};
		M.LocationRect = {
			SideInset + L.LocationLeft * Scale,
			L.LocationTop * Scale,
			460.f * Scale,
			168.f * Scale
		};
		const float ListW = L.ListWidth * Scale;
		const float MainListTop = L.MainListTop * Scale;
		const float EscapeListTop = L.EscapeListTop * Scale;
		const float FooterH = FMath::Max(52.f, L.EmblemSize) * Scale;
		const float FooterTop = M.Viewport.Y - L.FooterBottom * Scale - FooterH;

		M.MainListRect = {
			SideInset + L.ListLeft * Scale,
			MainListTop,
			ListW,
			FMath::Max(120.f * Scale, FooterTop - MainListTop - 16.f * Scale)
		};
		M.EscapeListRect = {
			SideInset + L.ListLeft * Scale,
			EscapeListTop,
			ListW,
			FMath::Max(160.f * Scale, FooterTop - EscapeListTop - 16.f * Scale)
		};

		const float MinPanelLeft = M.MainListRect.Right() + 36.f * Scale;
		const float PanelLeft = FMath::Max(SideInset + L.PanelLeft * Scale, MinPanelLeft);
		const float PanelRightLimit = M.Viewport.X - SideInset - 36.f * Scale;
		const float PanelWidth = FMath::Clamp(L.PanelWidth * Scale, 360.f * Scale, FMath::Max(360.f * Scale, PanelRightLimit - PanelLeft));
		const float PanelTop = L.PanelTop * Scale;
		const float PanelHeight = FMath::Clamp(L.PanelHeight * Scale, 280.f * Scale, M.Viewport.Y - 2.f * PanelTop);

		M.PanelRect = { PanelLeft, PanelTop, PanelWidth, PanelHeight };
		M.FooterRect = {
			SideInset + L.FooterLeft * Scale,
			FooterTop,
			FMath::Max(260.f * Scale, PanelLeft - (SideInset + L.FooterLeft * Scale) - 16.f * Scale),
			FooterH
		};
		return M;
	}

	EOutpostUnstuckDenyReason EvaluateUnstuckRequest(
		bool bPlayerAlive,
		double NowSeconds,
		double LastUnstuckSeconds,
		float CooldownSeconds,
		int32& OutRemainingSeconds)
	{
		OutRemainingSeconds = 0;
		if (!bPlayerAlive)
		{
			return EOutpostUnstuckDenyReason::Dead;
		}
		const double Elapsed = NowSeconds - LastUnstuckSeconds;
		if (CooldownSeconds > 0.f && Elapsed < static_cast<double>(CooldownSeconds))
		{
			OutRemainingSeconds = FMath::Max(1, FMath::CeilToInt(static_cast<float>(static_cast<double>(CooldownSeconds) - Elapsed)));
			return EOutpostUnstuckDenyReason::Cooldown;
		}
		return EOutpostUnstuckDenyReason::Allowed;
	}

	EOutpostUnstuckDenyReason ExecuteServerUnstuckTeleport(APlayerController* PC, UWorld* World)
	{
		if (!PC || !World || !PC->HasAuthority())
		{
			return EOutpostUnstuckDenyReason::NoAuthority;
		}
		APawn* Pawn = PC->GetPawn();
		if (!Pawn)
		{
			return EOutpostUnstuckDenyReason::Dead;
		}
		if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Pawn); Char && !Char->IsAlive())
		{
			return EOutpostUnstuckDenyReason::Dead;
		}

		// Prefer the quest subsystem's progress-aware safe respawn point (same logic as AOutpostCharacter::Respawn),
		// falling back to Post Relief / default spawn from graybox.json.
		FVector BaseLoc(0.f, 0.f, 110.f);
		FRotator BaseRot = FRotator::ZeroRotator;
		bool bResolvedFromQuest = false;
		if (const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(Pawn))
		{
			FTransform QuestRespawn;
			if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
				QuestSys && QuestSys->ResolveSafeRespawnTransformForCharacter(OutpostChar, QuestRespawn))
			{
				BaseLoc = QuestRespawn.GetLocation();
				BaseRot = QuestRespawn.GetRotation().Rotator();
				bResolvedFromQuest = true;
			}
		}
		if (!bResolvedFromQuest)
		{
			if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(World); Graybox && Graybox->IsLoaded())
			{
				const FOutpostGrayboxMarker* TargetMarker = Graybox->FindPlayerSpawn(TEXT("post_relief"));
				if (!TargetMarker)
				{
					TargetMarker = Graybox->FindPlayerSpawn(TEXT("relief"));
				}
				if (!TargetMarker)
				{
					TargetMarker = Graybox->FindDefaultPlayerSpawn();
				}
				if (TargetMarker)
				{
					BaseLoc = TargetMarker->Pos + FVector(0.f, 0.f, 95.f);
					BaseRot = FRotator(0.f, TargetMarker->bHasYaw ? TargetMarker->Yaw : 0.f, 0.f);
				}
			}
		}

		FVector SafeLoc = BaseLoc;
		bool bFoundSpot = World->FindTeleportSpot(Pawn, SafeLoc, BaseRot);
		if (!bFoundSpot)
		{
			const FRotationMatrix Basis(BaseRot);
			const FVector Forward = Basis.GetUnitAxis(EAxis::X);
			const FVector Right = Basis.GetUnitAxis(EAxis::Y);
			for (int32 Ring = 1; Ring <= 3 && !bFoundSpot; ++Ring)
			{
				const float Dist = Ring * 120.f;
				for (int32 Dir = 0; Dir < 8; ++Dir)
				{
					const float Rad = FMath::DegreesToRadians(Dir * 45.f);
					FVector Candidate = BaseLoc + (Forward * FMath::Cos(Rad) + Right * FMath::Sin(Rad)) * Dist;
					if (World->FindTeleportSpot(Pawn, Candidate, BaseRot))
					{
						SafeLoc = Candidate;
						bFoundSpot = true;
						break;
					}
				}
			}
		}

		if (!bFoundSpot || !Pawn->TeleportTo(SafeLoc, BaseRot, false, false))
		{
			return EOutpostUnstuckDenyReason::NoSafeSpot;
		}
		PC->ClientSetRotation(BaseRot, true);
		PC->SetControlRotation(BaseRot);
		return EOutpostUnstuckDenyReason::Allowed;
	}
}

// ---------------------------------------------------------------------------
// UOutpostUnstuckComponent (replicated client -> server Unstuck RPC)
// ---------------------------------------------------------------------------

UOutpostUnstuckComponent::UOutpostUnstuckComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UOutpostUnstuckComponent::ServerRequestUnstuck_Implementation()
{
	UWorld* World = GetWorld();
	if (!World || GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
		{
			PC = Cast<APlayerController>(OwnerPawn->GetController());
		}
	}
	if (!PC)
	{
		return;
	}

	const APawn* Pawn = PC->GetPawn();
	const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Pawn);
	const bool bAlive = Pawn != nullptr && (!Char || Char->IsAlive());

	float CooldownSeconds = 60.f;
	if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
	{
		CooldownSeconds = Menu->GetConfig().UnstuckCooldownSeconds;
	}

	int32 Remaining = 0;
	const double Now = World->GetTimeSeconds();
	EOutpostUnstuckDenyReason Check = OutpostMenuRules::EvaluateUnstuckRequest(bAlive, Now, LastUnstuckServerTime, CooldownSeconds, Remaining);
	if (Check == EOutpostUnstuckDenyReason::Allowed)
	{
		Check = OutpostMenuRules::ExecuteServerUnstuckTeleport(PC, World);
		if (Check == EOutpostUnstuckDenyReason::Allowed)
		{
			LastUnstuckServerTime = Now;
			ClientUnstuckResult(true, TEXT("UnstuckSuccess"), 0);
			return;
		}
	}

	if (Check == EOutpostUnstuckDenyReason::Cooldown)
	{
		ClientUnstuckResult(false, TEXT("UnstuckCooldown"), Remaining);
	}
	else if (Check == EOutpostUnstuckDenyReason::Dead)
	{
		ClientUnstuckResult(false, TEXT("UnstuckDead"), 0);
	}
	else
	{
		ClientUnstuckResult(false, TEXT("UnstuckNoSpot"), 0);
	}
}

void UOutpostUnstuckComponent::ClientUnstuckResult_Implementation(bool bSuccess, const FString& MessageKey, int32 RemainingSeconds)
{
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
	{
		Menu->NotifyUnstuckFeedback(bSuccess, MessageKey, RemainingSeconds);
	}
}

// ---------------------------------------------------------------------------
// FOutpostMenuInputProcessor (global Slate input hook for Esc / Menu / Rebind / Device auto-detect)
// ---------------------------------------------------------------------------

class FOutpostMenuInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostMenuInputProcessor(UOutpostMenuSubsystem* InOwner)
		: Owner(InOwner)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreProcessKeyDown(InKeyEvent) : false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreProcessKeyUp(InKeyEvent) : false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreProcessAnalog(InAnalogInputEvent) : false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreProcessMouseDown(MouseEvent) : false;
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreProcessMouseUp(MouseEvent) : false;
	}

	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreProcessMouseWheel(InWheelEvent) : false;
	}

	virtual const TCHAR* GetDebugName() const override
	{
		return TEXT("OutpostMenuInputProcessor");
	}

private:
	TWeakObjectPtr<UOutpostMenuSubsystem> Owner;
};

// ---------------------------------------------------------------------------
// SOutpostMenuWidget (pure Slate Main Menu, Escape Menu, Settings & Credits)
// ---------------------------------------------------------------------------

class SOutpostMenuWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostMenuWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UOutpostMenuSubsystem>, OwnerSubsystem)
		SLATE_ARGUMENT(const FOutpostMenuConfig*, Config)
		SLATE_ARGUMENT(const FSlateBrush*, BgMainBrush)
		SLATE_ARGUMENT(const FSlateBrush*, TitleLogoBrush)
		SLATE_ARGUMENT(const FSlateBrush*, TagIntactBrush)
		SLATE_ARGUMENT(const FSlateBrush*, TagSeamBrush)
		SLATE_ARGUMENT(const FSlateBrush*, EmblemBrush)
		SLATE_ARGUMENT(const FSlateBrush*, PlateFrameBrush)
		SLATE_ARGUMENT(const FSlateBrush*, PanelFrameBrush)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPtr = InArgs._OwnerSubsystem;
		ConfigPtr = InArgs._Config;
		BgMainBrushPtr = InArgs._BgMainBrush;
		TitleLogoBrushPtr = InArgs._TitleLogoBrush;
		TagIntactBrushPtr = InArgs._TagIntactBrush;
		TagSeamBrushPtr = InArgs._TagSeamBrush;
		EmblemBrushPtr = InArgs._EmblemBrush;
		PlateFrameBrushPtr = InArgs._PlateFrameBrush;
		PanelFrameBrushPtr = InArgs._PanelFrameBrush;

		SetVisibility(EVisibility::Collapsed);
		if (ConfigPtr)
		{
			Pendulum.Initialize(ConfigPtr->Pendulum);
			InitSparks(ConfigPtr->Pendulum.SparkCount);
		}
		LoadFonts();
		ScratchVerts.Reserve(4096);
		ScratchIndices.Reserve(8192);
	}

	void ResetTransientInputState()
	{
		DraggingSliderIndex = INDEX_NONE;
		HeldAnalogDir = EMenuNavDir::None;
		StickX = 0.f;
		StickY = 0.f;
		RightStickY = 0.f;
		NextAnalogRepeatTime = 0.0;
		HeldGamepadModifier = EKeys::Invalid;
		LastPointerTagX = -1.f;
	}

	void ResetNavigationForScreen(EOutpostMenuScreen Screen)
	{
		SubPage = EOutpostMenuSubPage::None;
		FocusZone = EMenuFocusZone::LeftList;
		SelectedListIndex = 0;
		ConfirmKind = EMenuConfirmKind::None;
		ConfirmChoice = 0;
		VideoConfirmChoice = 0;
		OverlayButtonChoice = 0;
		FocusedPanelItem = 0;
		PanelScrollOffset = 0.f;
		WaitingBindIndex = INDEX_NONE;
		ResetTransientInputState();
		if (Screen == EOutpostMenuScreen::MainMenu)
		{
			SetStatus(FString());
		}
	}

	void SetStatus(const FString& InMessage, float DurationSeconds = 8.f)
	{
		StatusMessage = InMessage;
		StatusExpireTime = InMessage.IsEmpty() ? 0.0 : (FPlatformTime::Seconds() + DurationSeconds);
	}

	bool IsWaitingForKeyBind() const
	{
		return WaitingBindIndex != INDEX_NONE;
	}

	EOutpostMenuSubPage GetSubPage() const { return SubPage; }

	void StepAnimations(float DeltaTime)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen())
		{
			return;
		}
		if (!StatusMessage.IsEmpty() && StatusExpireTime > 0.0 && FPlatformTime::Seconds() > StatusExpireTime)
		{
			StatusMessage.Empty();
			StatusExpireTime = 0.0;
		}

		// Clear transient drag/stick states immediately if the application lost focus (Alt-Tab safety net).
		if (FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive())
		{
			ResetTransientInputState();
		}

		// Analog stick repeat tick (strictly modal when 15-s video confirmation overlay is open)
		const UOutpostSettings* Settings = Sub->GetSettings();
		const bool bVideoConfirmModal = Settings && Settings->HasPendingVideoModeConfirm();
		if (HeldAnalogDir != EMenuNavDir::None)
		{
			const double Now = FPlatformTime::Seconds();
			if (Now >= NextAnalogRepeatTime)
			{
				NextAnalogRepeatTime = Now + AnalogHoldRepeatSec;
				if (bVideoConfirmModal)
				{
					if (HeldAnalogDir == EMenuNavDir::Left || HeldAnalogDir == EMenuNavDir::Right)
					{
						VideoConfirmChoice = 1 - VideoConfirmChoice;
					}
				}
				else
				{
					Navigate(HeldAnalogDir);
				}
			}
		}

		// Smooth right-stick scroll for Credits and Settings panels (blocked while video confirmation modal is open).
		if (!bVideoConfirmModal
			&& (SubPage == EOutpostMenuSubPage::Credits || SubPage == EOutpostMenuSubPage::Settings)
			&& FMath::Abs(RightStickY) > 0.22f
			&& CachedMaxScroll > 0.f)
		{
			const float ScrollSpeed = 520.f * FMath::Clamp(DeltaTime, 0.f, 0.06f);
			PanelScrollOffset = FMath::Clamp(PanelScrollOffset - RightStickY * ScrollSpeed, 0.f, CachedMaxScroll);
		}

		const bool bReducedMotion = Settings && Settings->IsReducedMotionEnabled();
		if (bReducedMotion)
		{
			if (!bWasReducedMotion)
			{
				Pendulum.ResetToRest();
			}
			bWasReducedMotion = true;
			return;
		}
		bWasReducedMotion = false;

		const float Dt = FMath::Clamp(DeltaTime, 0.f, 0.06f);
		AnimTime += Dt;
		if (Sub->GetScreen() == EOutpostMenuScreen::MainMenu)
		{
			Pendulum.Step(Dt, false);
			for (FMenuSpark& S : Sparks)
			{
				S.Y -= S.SpeedY * Dt;
				S.X += (FMath::Sin(AnimTime * 1.11f + S.Phase) * 14.f + 10.f) * Dt;
				if (S.Y < -12.f)
				{
					S.Y = 1092.f;
					S.X = FMath::Fmod(S.X + 731.f, 1920.f);
					if (S.X < 0.f)
					{
						S.X += 1920.f;
					}
				}
			}
		}
	}

	bool ProcessPreKeyDown(const FKeyEvent& KeyEvent)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen())
		{
			return false;
		}

		const FKey Key = KeyEvent.GetKey();
		const FKey VirtualAcceptKey = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
		const bool bIsAcceptKey = (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == VirtualAcceptKey || Key == EKeys::Gamepad_FaceButton_Bottom);
		const bool bGamepad = Key.IsGamepadKey();
		Sub->SetLastInputWasGamepad(bGamepad);

		// 15-second provisional display mode / resolution confirmation overlay intercepts input first.
		if (UOutpostSettings* SettingsForConfirm = Sub->GetSettings(); SettingsForConfirm && SettingsForConfirm->HasPendingVideoModeConfirm())
		{
			if (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Tab
				|| Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right)
			{
				VideoConfirmChoice = 1 - VideoConfirmChoice;
				return true;
			}
			if (bIsAcceptKey)
			{
				if (VideoConfirmChoice == 1)
				{
					SettingsForConfirm->ConfirmPendingVideoMode();
				}
				else
				{
					SettingsForConfirm->RevertPendingVideoMode();
					SetStatus(OutpostMenuRules::GetLocalizedText(TEXT("VideoRevertedNotice"), TEXT("Display settings were reverted.")).ToString(), 5.f);
				}
				VideoConfirmChoice = 0;
				return true;
			}
			if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
			{
				SettingsForConfirm->RevertPendingVideoMode();
				VideoConfirmChoice = 0;
				SetStatus(OutpostMenuRules::GetLocalizedText(TEXT("VideoRevertedNotice"), TEXT("Display settings were reverted.")).ToString(), 5.f);
				return true;
			}
			return true;
		}

		// Key / button rebinding capture mode
		if (WaitingBindIndex != INDEX_NONE)
		{
			UOutpostSettings* Settings = Sub->GetSettings();
			if (!Settings)
			{
				WaitingBindIndex = INDEX_NONE;
				return true;
			}
			const EOutpostInputDevice Dev = Settings->GetData().ActiveDevice;

			if (Key == EKeys::Escape || (bGamepad && Key == EKeys::Gamepad_Special_Right))
			{
				WaitingBindIndex = INDEX_NONE;
				HeldGamepadModifier = EKeys::Invalid;
				SetStatus(FString());
				return true;
			}

			if (Dev == EOutpostInputDevice::KeyboardMouse)
			{
				if (Key == EKeys::BackSpace || Key == EKeys::Delete)
				{
					Settings->ClearActionBinding(Dev, WaitingBindIndex);
					WaitingBindIndex = INDEX_NONE;
					SetStatus(FString());
					return true;
				}
				if (IsBindableKeyboardOrMouseKey(Key))
				{
					CommitRebind(Dev, WaitingBindIndex, Key.GetFName().ToString(), FString());
					return true;
				}
				return true;
			}
			else
			{
				// Controller rebind: ignore initial press bounce for 250ms and track LB / L3 chord modifiers.
				if (FPlatformTime::Seconds() - WaitingBindStartTime < BindArmDelaySec)
				{
					return true;
				}
				if (IsControllerChordModifier(Key) && !HeldGamepadModifier.IsValid())
				{
					HeldGamepadModifier = Key;
					return true;
				}
				if (IsBindableGamepadKey(Key))
				{
					const FString ModStr = (HeldGamepadModifier.IsValid() && HeldGamepadModifier != Key)
						? HeldGamepadModifier.GetFName().ToString()
						: FString();
					CommitRebind(Dev, WaitingBindIndex, Key.GetFName().ToString(), ModStr);
					HeldGamepadModifier = EKeys::Invalid;
					return true;
				}
				return true;
			}
		}

		// Connection overlay or active server search intercepts input cleanly.
		const FOutpostSessionOverlayModel SessionModel = Sub->GetSessionOverlayModel();
		if (Sub->GetScreen() == EOutpostMenuScreen::ConnectionOverlay || SessionModel.bShowConnectionOverlay)
		{
			if (SessionModel.bShowPlayOfflineButton && SessionModel.bShowMainMenuButton)
			{
				if (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Tab)
				{
					OverlayButtonChoice = 1 - OverlayButtonChoice;
					return true;
				}
				if (bIsAcceptKey)
				{
					if (OverlayButtonChoice == 0)
					{
						Sub->PlayOfflineRequested();
					}
					else
					{
						Sub->ReturnToMainMenuRequested();
					}
					return true;
				}
				if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
				{
					Sub->ReturnToMainMenuRequested();
					return true;
				}
			}
			else if (SessionModel.bShowCancelButton)
			{
				if (Key == EKeys::Escape || bIsAcceptKey || Key == EKeys::Gamepad_FaceButton_Right)
				{
					Sub->CancelSessionRequested();
					return true;
				}
			}
			return true;
		}
		if (SessionModel.bShowSearchingInline && Sub->GetScreen() == EOutpostMenuScreen::MainMenu)
		{
			if (Key == EKeys::Escape || bIsAcceptKey || Key == EKeys::Gamepad_FaceButton_Right)
			{
				Sub->CancelSessionRequested();
				return true;
			}
			return true;
		}

		// Standard menu navigation (keyboard + controller)
		if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
		{
			if (Key == EKeys::Gamepad_Special_Right && Sub->GetScreen() == EOutpostMenuScreen::EscapeMenu)
			{
				Sub->CloseMenu();
				return true;
			}
			HandleBackAction();
			return true;
		}
		if (Key == EKeys::Gamepad_FaceButton_Right)
		{
			if (FocusZone == EMenuFocusZone::RightPanel && SubPage == EOutpostMenuSubPage::Settings)
			{
				FocusZone = EMenuFocusZone::LeftList;
				SelectedListIndex = static_cast<int32>(ActiveSettingsTab);
				return true;
			}
			HandleBackAction();
			return true;
		}
		if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up)
		{
			Navigate(EMenuNavDir::Up);
			return true;
		}
		if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down)
		{
			Navigate(EMenuNavDir::Down);
			return true;
		}
		if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left)
		{
			Navigate(EMenuNavDir::Left);
			return true;
		}
		if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right)
		{
			Navigate(EMenuNavDir::Right);
			return true;
		}
		if (Key == EKeys::Tab && SubPage == EOutpostMenuSubPage::Settings)
		{
			FocusZone = (FocusZone == EMenuFocusZone::RightPanel) ? EMenuFocusZone::LeftList : EMenuFocusZone::RightPanel;
			return true;
		}
		if (SubPage == EOutpostMenuSubPage::Credits)
		{
			if (Key == EKeys::PageDown)
			{
				PanelScrollOffset = FMath::Clamp(PanelScrollOffset + 280.f, 0.f, CachedMaxScroll);
				return true;
			}
			if (Key == EKeys::PageUp)
			{
				PanelScrollOffset = FMath::Clamp(PanelScrollOffset - 280.f, 0.f, CachedMaxScroll);
				return true;
			}
			if (Key == EKeys::Home)
			{
				PanelScrollOffset = 0.f;
				return true;
			}
			if (Key == EKeys::End)
			{
				PanelScrollOffset = CachedMaxScroll;
				return true;
			}
		}
		if (SubPage == EOutpostMenuSubPage::Settings && (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder))
		{
			const int32 TabCount = static_cast<int32>(EOutpostSettingsTab::Count);
			const int32 Delta = (Key == EKeys::Gamepad_RightShoulder) ? 1 : (TabCount - 1);
			SelectSettingsTab(static_cast<EOutpostSettingsTab>((static_cast<int32>(ActiveSettingsTab) + Delta) % TabCount));
			return true;
		}
		if (bIsAcceptKey)
		{
			ActivateFocusedItem();
			return true;
		}
		// Consume all other keys while menu is open so gameplay does not accidentally fire underneath.
		return true;
	}

	bool ProcessPreKeyUp(const FKeyEvent& KeyEvent)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen())
		{
			return false;
		}
		const FKey Key = KeyEvent.GetKey();
		if (WaitingBindIndex != INDEX_NONE && HeldGamepadModifier.IsValid() && Key == HeldGamepadModifier)
		{
			// Modifier released alone -> bind the modifier key itself (e.g. L3 for Sprint).
			UOutpostSettings* Settings = Sub->GetSettings();
			if (Settings && Settings->GetData().ActiveDevice == EOutpostInputDevice::Controller
				&& (FPlatformTime::Seconds() - WaitingBindStartTime >= BindArmDelaySec))
			{
				CommitRebind(EOutpostInputDevice::Controller, WaitingBindIndex, Key.GetFName().ToString(), FString());
			}
			HeldGamepadModifier = EKeys::Invalid;
			return true;
		}
		// Consume key-up while menu is open so gameplay input does not desynchronize.
		return true;
	}

	bool ProcessPreAnalog(const FAnalogInputEvent& AnalogEvent)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen())
		{
			return false;
		}
		if (WaitingBindIndex != INDEX_NONE)
		{
			return true;
		}
		const FKey Key = AnalogEvent.GetKey();
		const float Value = AnalogEvent.GetAnalogValue();
		if (Key == EKeys::Gamepad_LeftX)
		{
			StickX = Value;
		}
		else if (Key == EKeys::Gamepad_LeftY)
		{
			StickY = Value;
		}
		else if (Key == EKeys::Gamepad_RightY)
		{
			RightStickY = (FMath::Abs(Value) > 0.22f) ? Value : 0.f;
			if (FMath::Abs(Value) > 0.25f)
			{
				Sub->SetLastInputWasGamepad(true);
			}
			return true;
		}
		else
		{
			// Consume all other analog axes (e.g. right stick look, triggers) while menu is open.
			return true;
		}

		if (FMath::Abs(StickX) > 0.25f || FMath::Abs(StickY) > 0.25f)
		{
			Sub->SetLastInputWasGamepad(true);
		}

		const UOutpostSettings* SettingsModal = Sub->GetSettings();
		const bool bVideoConfirmModal = SettingsModal && SettingsModal->HasPendingVideoModeConfirm();
		if (bVideoConfirmModal)
		{
			// Strictly modal: only Left/Right toggles Revert <-> Keep, never navigates settings behind the overlay.
			RightStickY = 0.f;
			EMenuNavDir ModalDir = EMenuNavDir::None;
			if (StickX < -AnalogDeadzone) ModalDir = EMenuNavDir::Left;
			else if (StickX > AnalogDeadzone) ModalDir = EMenuNavDir::Right;
			if (ModalDir != HeldAnalogDir)
			{
				HeldAnalogDir = ModalDir;
				if (ModalDir != EMenuNavDir::None)
				{
					NextAnalogRepeatTime = FPlatformTime::Seconds() + AnalogFirstRepeatSec;
					VideoConfirmChoice = 1 - VideoConfirmChoice;
				}
			}
			return true;
		}

		EMenuNavDir Dir = EMenuNavDir::None;
		if (StickY > AnalogDeadzone) Dir = EMenuNavDir::Up;
		else if (StickY < -AnalogDeadzone) Dir = EMenuNavDir::Down;
		else if (StickX < -AnalogDeadzone) Dir = EMenuNavDir::Left;
		else if (StickX > AnalogDeadzone) Dir = EMenuNavDir::Right;

		if (Dir != HeldAnalogDir)
		{
			HeldAnalogDir = Dir;
			if (Dir != EMenuNavDir::None)
			{
				NextAnalogRepeatTime = FPlatformTime::Seconds() + AnalogFirstRepeatSec;
				Navigate(Dir);
			}
		}
		return true;
	}

	bool ProcessPreMouseDown(const FPointerEvent& MouseEvent)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen())
		{
			return false;
		}
		Sub->SetLastInputWasGamepad(false);

		if (WaitingBindIndex != INDEX_NONE)
		{
			UOutpostSettings* Settings = Sub->GetSettings();
			if (Settings && Settings->GetData().ActiveDevice == EOutpostInputDevice::KeyboardMouse)
			{
				const FKey Btn = MouseEvent.GetEffectingButton();
				if (IsBindableKeyboardOrMouseKey(Btn))
				{
					CommitRebind(EOutpostInputDevice::KeyboardMouse, WaitingBindIndex, Btn.GetFName().ToString(), FString());
					return true;
				}
			}
		}
		return false;
	}

	bool ProcessPreMouseUp(const FPointerEvent&)
	{
		// Leave DraggingSliderIndex intact so SOutpostMenuWidget::OnMouseButtonUp releases Slate mouse capture cleanly.
		return false;
	}

	bool ProcessPreMouseWheel(const FPointerEvent& WheelEvent)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen())
		{
			return false;
		}
		if (WaitingBindIndex != INDEX_NONE)
		{
			UOutpostSettings* Settings = Sub->GetSettings();
			if (Settings && Settings->GetData().ActiveDevice == EOutpostInputDevice::KeyboardMouse)
			{
				const FKey WheelKey = WheelEvent.GetWheelDelta() > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown;
				CommitRebind(EOutpostInputDevice::KeyboardMouse, WaitingBindIndex, WheelKey.GetFName().ToString(), FString());
				return true;
			}
		}
		return false;
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(1920.0, 1080.0);
	}

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen() || !ConfigPtr)
		{
			return FReply::Unhandled();
		}
		Sub->SetLastInputWasGamepad(false);
		if (const UOutpostSettings* SettingsModal = Sub->GetSettings(); SettingsModal && SettingsModal->HasPendingVideoModeConfirm())
		{
			// Strictly modal: block hover/slider/tag interaction behind the 15-s display confirmation dialog.
			return FReply::Handled();
		}
		const FVector2f ViewSize(MyGeometry.GetLocalSize());
		const FVector2f LocalPos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		const FOutpostMenuLayoutMetrics M = OutpostMenuRules::ComputeLayoutMetrics(ViewSize, *ConfigPtr);

		// Dragging a settings slider
		if (DraggingSliderIndex != INDEX_NONE)
		{
			ApplySliderAtX(DraggingSliderIndex, LocalPos.X);
			return FReply::Handled();
		}

		// Nudging the hanging dog tags in the main menu
		if (Sub->GetScreen() == EOutpostMenuScreen::MainMenu && M.TagsRect.Contains(LocalPos))
		{
			const float TagLocalX = ((LocalPos.X - M.TagsRect.Left) / FMath::Max(1.f, M.TagsRect.Width)) * ConfigPtr->Layout.TagsWidth;
			const UOutpostSettings* Settings = Sub->GetSettings();
			const bool bReducedMotion = Settings && Settings->IsReducedMotionEnabled();
			if (LastPointerTagX >= 0.f)
			{
				Pendulum.NudgeByPointerDeltaX(TagLocalX - LastPointerTagX, bReducedMotion);
			}
			LastPointerTagX = TagLocalX;
		}
		else
		{
			LastPointerTagX = -1.f;
		}

		// Hover highlight on left list items
		for (int32 i = 0; i < CachedListHitRects.Num(); ++i)
		{
			if (CachedListHitRects[i].Contains(LocalPos))
			{
				SelectedListIndex = i;
				FocusZone = EMenuFocusZone::LeftList;
				break;
			}
		}

		// Hover highlight on right panel items (only inside scroll clip or on Reset button)
		if (SubPage == EOutpostMenuSubPage::Settings && M.PanelRect.Contains(LocalPos))
		{
			if (CachedResetButtonRect.Contains(LocalPos) && !CachedPanelHitRects.IsEmpty())
			{
				FocusedPanelItem = CachedPanelHitRects.Num() - 1;
				FocusZone = EMenuFocusZone::RightPanel;
			}
			else if (CachedScrollViewportRect.Contains(LocalPos))
			{
				for (int32 i = 0; i + 1 < CachedPanelHitRects.Num(); ++i)
				{
					if (CachedPanelHitRects[i].Contains(LocalPos))
					{
						FocusedPanelItem = i;
						FocusZone = EMenuFocusZone::RightPanel;
						break;
					}
				}
			}
		}
		return FReply::Handled();
	}

	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override
	{
		LastPointerTagX = -1.f;
	}

	virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override
	{
		ResetTransientInputState();
		SLeafWidget::OnFocusLost(InFocusEvent);
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
	{
		DraggingSliderIndex = INDEX_NONE;
		LastPointerTagX = -1.f;
		SLeafWidget::OnMouseCaptureLost(CaptureLostEvent);
	}

	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen() || !ConfigPtr)
		{
			return FReply::Unhandled();
		}
		if (const UOutpostSettings* SettingsModal = Sub->GetSettings(); SettingsModal && SettingsModal->HasPendingVideoModeConfirm())
		{
			return FReply::Handled();
		}
		if (SubPage == EOutpostMenuSubPage::Settings || SubPage == EOutpostMenuSubPage::Credits)
		{
			const float Step = 56.f * FMath::Clamp(MyGeometry.GetLocalSize().Y / 1080.f, 0.7f, 2.f);
			PanelScrollOffset = FMath::Clamp(PanelScrollOffset - MouseEvent.GetWheelDelta() * Step, 0.f, CachedMaxScroll);
			return FReply::Handled();
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen() || !ConfigPtr)
		{
			return FReply::Unhandled();
		}
		if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Handled();
		}
		Sub->SetLastInputWasGamepad(false);
		const FVector2f LocalPos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));

		// 15-second display mode confirmation overlay buttons
		if (UOutpostSettings* SettingsForConfirm = Sub->GetSettings(); SettingsForConfirm && SettingsForConfirm->HasPendingVideoModeConfirm())
		{
			if (CachedVideoConfirmKeepRect.Contains(LocalPos))
			{
				SettingsForConfirm->ConfirmPendingVideoMode();
				VideoConfirmChoice = 0;
				return FReply::Handled();
			}
			if (CachedVideoConfirmRevertRect.Contains(LocalPos))
			{
				SettingsForConfirm->RevertPendingVideoMode();
				VideoConfirmChoice = 0;
				SetStatus(OutpostMenuRules::GetLocalizedText(TEXT("VideoRevertedNotice"), TEXT("Display settings were reverted.")).ToString(), 5.f);
				return FReply::Handled();
			}
			return FReply::Handled();
		}

		// Session search cancel & connection overlay buttons
		const FOutpostSessionOverlayModel SessionModel = Sub->GetSessionOverlayModel();
		if (Sub->GetScreen() == EOutpostMenuScreen::ConnectionOverlay || SessionModel.bShowConnectionOverlay)
		{
			if (SessionModel.bShowCancelButton && CachedSessionPrimaryBtnRect.Contains(LocalPos))
			{
				Sub->CancelSessionRequested();
				return FReply::Handled();
			}
			if (SessionModel.bShowPlayOfflineButton && CachedSessionPrimaryBtnRect.Contains(LocalPos))
			{
				Sub->PlayOfflineRequested();
				return FReply::Handled();
			}
			if (SessionModel.bShowMainMenuButton && CachedSessionSecondaryBtnRect.Contains(LocalPos))
			{
				Sub->ReturnToMainMenuRequested();
				return FReply::Handled();
			}
			return FReply::Handled();
		}
		if (SessionModel.bShowSearchingInline && CachedSessionPrimaryBtnRect.Contains(LocalPos))
		{
			Sub->CancelSessionRequested();
			return FReply::Handled();
		}

		// Inline confirm buttons
		if (ConfirmKind != EMenuConfirmKind::None)
		{
			if (CachedConfirmYesRect.Contains(LocalPos))
			{
				ConfirmChoice = 1;
				ExecuteConfirmYes();
				return FReply::Handled();
			}
			if (CachedConfirmStayRect.Contains(LocalPos))
			{
				ConfirmKind = EMenuConfirmKind::None;
				FocusZone = EMenuFocusZone::LeftList;
				return FReply::Handled();
			}
		}

		// Left list click
		for (int32 i = 0; i < CachedListHitRects.Num(); ++i)
		{
			if (CachedListHitRects[i].Contains(LocalPos))
			{
				SelectedListIndex = i;
				FocusZone = EMenuFocusZone::LeftList;
				ActivateLeftListItem(i);
				return FReply::Handled();
			}
		}

		// Right panel click (settings controls, keybindings, language grid, reset button)
		if (SubPage == EOutpostMenuSubPage::Settings)
		{
			if (CachedResetButtonRect.Contains(LocalPos))
			{
				ResetCurrentTab();
				return FReply::Handled();
			}

			// Choice left/right arrows and sliders first (only inside scroll viewport)
			if (CachedScrollViewportRect.Contains(LocalPos))
			{
				for (int32 r = 0; r < CachedSettingRowCount; ++r)
				{
					if (CachedChoiceLeftRects.IsValidIndex(r) && CachedChoiceLeftRects[r].Contains(LocalPos))
					{
						FocusedPanelItem = r;
						FocusZone = EMenuFocusZone::RightPanel;
						AdjustSettingRow(r, -1);
						return FReply::Handled();
					}
					if (CachedChoiceRightRects.IsValidIndex(r) && CachedChoiceRightRects[r].Contains(LocalPos))
					{
						FocusedPanelItem = r;
						FocusZone = EMenuFocusZone::RightPanel;
						AdjustSettingRow(r, 1);
						return FReply::Handled();
					}
					if (CachedSliderTrackRects.IsValidIndex(r) && CachedSliderTrackRects[r].Width > 1.f && CachedSliderTrackRects[r].Contains(LocalPos))
					{
						FocusedPanelItem = r;
						FocusZone = EMenuFocusZone::RightPanel;
						DraggingSliderIndex = r;
						ApplySliderAtX(r, LocalPos.X);
						return FReply::Handled().CaptureMouse(SharedThis(this));
					}
				}

				for (int32 i = 0; i + 1 < CachedPanelHitRects.Num(); ++i)
				{
					if (CachedPanelHitRects[i].Contains(LocalPos))
					{
						FocusedPanelItem = i;
						FocusZone = EMenuFocusZone::RightPanel;
						ActivateRightPanelItem(i);
						return FReply::Handled();
					}
				}
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (DraggingSliderIndex != INDEX_NONE && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			DraggingSliderIndex = INDEX_NONE;
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Handled();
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
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsMenuOpen() || !ConfigPtr)
		{
			return LayerId;
		}
		if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}

		const FVector2f ViewSize(AllottedGeometry.GetLocalSize());
		if (ViewSize.X < 64.f || ViewSize.Y < 64.f)
		{
			return LayerId;
		}

		const FOutpostMenuConfig& Cfg = *ConfigPtr;
		const FOutpostMenuLayoutMetrics M = OutpostMenuRules::ComputeLayoutMetrics(ViewSize, Cfg);
		const UOutpostSettings* Settings = Sub->GetSettings();
		const bool bStrongOutlines = Settings && Settings->GetData().bStrongTextOutlines;
		EnsureFontsForScale(M.Scale, bStrongOutlines);

		const FLinearColor Ink = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.Ink, FLinearColor(0.925f, 0.886f, 0.784f, 1.f));
		const FLinearColor InkBright = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.InkBright, FLinearColor(1.f, 0.953f, 0.831f, 1.f));
		const FLinearColor Gold = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.Gold, FLinearColor(1.f, 0.776f, 0.361f, 1.f));
		const FLinearColor Dim = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.Dim, FLinearColor(0.741f, 0.698f, 0.596f, 1.f));
		const FLinearColor Danger = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.Danger, FLinearColor(1.f, 0.478f, 0.345f, 1.f));
		const FLinearColor DangerBg = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.DangerBg, FLinearColor(0.624f, 0.184f, 0.110f, 1.f));
		const FLinearColor PanelBg = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.PanelBg, FLinearColor(0.067f, 0.063f, 0.059f, 0.94f));
		const FLinearColor Border = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.Border, FLinearColor(0.490f, 0.455f, 0.392f, 1.f));
		const FLinearColor Shadow = FOutpostMenuColorsConfig::ToLinearColor(Cfg.Colors.Shadow, FLinearColor(0.047f, 0.043f, 0.039f, 1.f));

		const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		const FSlateResourceHandle WhiteHandle = Renderer->GetResourceHandle(WhiteBrush);

		const bool bIsMain = (Sub->GetScreen() == EOutpostMenuScreen::MainMenu);
		const bool bIsConnectionOverlay = (Sub->GetScreen() == EOutpostMenuScreen::ConnectionOverlay);
		const bool bHasSubPage = (SubPage != EOutpostMenuSubPage::None);

		if (bIsConnectionOverlay)
		{
			return PaintConnectionOverlay(AllottedGeometry, Transform, OutDrawElements, LayerId, M, Cfg, Sub, Ink, InkBright, Gold, Dim, PanelBg, Border, Shadow, WhiteHandle);
		}

		// 1. Background image (Main Menu: full-bleed cover painted background; Escape Menu: live 3D game visible behind)
		if (bIsMain)
		{
			if (BgMainBrushPtr && BgMainBrushPtr->GetResourceObject())
			{
				const FSlateResourceHandle BgHandle = Renderer->GetResourceHandle(*BgMainBrushPtr);
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendCoverTexturedRect(Transform, ViewSize, FVector2f(BgMainBrushPtr->GetImageSize()), FColor::White);
				FlushCustomVerts(OutDrawElements, LayerId++, BgHandle);
			}
			else
			{
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(Transform, 0.f, 0.f, ViewSize.X, ViewSize.Y, FLinearColor(0.047f, 0.043f, 0.039f, 1.f));
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			}
		}

		// 2. Left readability gradient + subpage dimming + floating sparks
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		if (bIsMain)
		{
			AppendHorizontalGradient(Transform, 0.f, ViewSize.X * 0.42f, ViewSize.Y, FLinearColor(0.031f, 0.027f, 0.031f, 0.58f), FLinearColor(0.031f, 0.027f, 0.031f, 0.f));
		}
		else
		{
			AppendHorizontalGradient(Transform, 0.f, ViewSize.X * 0.24f, ViewSize.Y, FLinearColor(0.035f, 0.031f, 0.027f, 0.94f), FLinearColor(0.035f, 0.031f, 0.027f, 0.88f));
			AppendHorizontalGradient(Transform, ViewSize.X * 0.24f, ViewSize.X * 0.52f, ViewSize.Y, FLinearColor(0.035f, 0.031f, 0.027f, 0.88f), FLinearColor(0.035f, 0.031f, 0.027f, 0.f));
		}
		if (bHasSubPage)
		{
			AppendRectVerts(Transform, 0.f, 0.f, ViewSize.X, ViewSize.Y, FLinearColor(0.024f, 0.020f, 0.020f, 0.50f));
		}
		if (bIsMain && !(Settings && Settings->IsReducedMotionEnabled()))
		{
			for (const FMenuSpark& S : Sparks)
			{
				const float Alpha = 0.25f + 0.5f * FMath::Abs(FMath::Sin(AnimTime * 1.42f + S.Phase));
				const FVector2f Pos((S.X / 1920.f) * ViewSize.X, (S.Y / 1080.f) * ViewSize.Y);
				AppendDiscVerts(Transform, Pos, S.Size * M.Scale, 8, FLinearColor(1.f, 0.682f, 0.290f, 1.f), Alpha);
			}
		}
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		// 3. Header: Main Menu logo + swinging dog tags OR Escape Menu live location + active quest
		if (bIsMain)
		{
			if (TitleLogoBrushPtr && TitleLogoBrushPtr->GetResourceObject())
			{
				const FSlateResourceHandle LogoHandle = Renderer->GetResourceHandle(*TitleLogoBrushPtr);
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendTexturedRect(Transform, M.TitleRect.Left, M.TitleRect.Top, M.TitleRect.Width, M.TitleRect.Height, FColor::White);
				FlushCustomVerts(OutDrawElements, LayerId++, LogoHandle);
			}
			else
			{
				DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId++, TEXT("DOWN COMES HEAVEN"), FontTitleBig,
					FVector2f(M.TitleRect.Left, M.TitleRect.Top + M.TitleRect.Height * 0.5f), 0.f, 0.5f, InkBright);
			}

			LayerId = PaintDogTags(Transform, OutDrawElements, LayerId, M, Cfg, WhiteHandle, Renderer);
		}
		else
		{
			const float S = M.Scale;
			const FString LocTitle = Sub->GetEscapeLocationTitle().ToString();
			const FString RegionLine = Sub->GetEscapeRegionLine().ToString();
			const FString QuestLine = Sub->GetEscapeQuestLine().ToString();

			DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId, LocTitle, FontTitleBig,
				FVector2f(M.LocationRect.Left, M.LocationRect.Top), 0.f, 0.f, InkBright);
			DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId, RegionLine, FontBody,
				FVector2f(M.LocationRect.Left, M.LocationRect.Top + 68.f * S), 0.f, 0.f, Dim);
			if (!QuestLine.IsEmpty())
			{
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				const float QuestY = M.LocationRect.Top + 118.f * S;
				AppendDiamondVerts(Transform, FVector2f(M.LocationRect.Left + 10.f * S, QuestY), 8.f * S, Gold, 1.f);
				FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
				DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId + 1, QuestLine, FontBody,
					FVector2f(M.LocationRect.Left + 28.f * S, QuestY), 0.f, 0.5f, Ink);
			}
			LayerId += 2;
		}

		// 4. Left navigation list (identical placement across Main Menu, Escape Menu, Settings and Credits)
		LayerId = PaintLeftList(AllottedGeometry, Transform, OutDrawElements, LayerId, M, Cfg, Sub, Ink, InkBright, Gold, Dim, Danger, DangerBg, Border, Shadow, WhiteHandle, Renderer);

		// 5. Right panel (Settings or Credits)
		if (SubPage == EOutpostMenuSubPage::Settings)
		{
			LayerId = PaintSettingsPanel(AllottedGeometry, Transform, OutDrawElements, LayerId, M, Cfg, Sub, Ink, InkBright, Gold, Dim, Danger, PanelBg, Border, Shadow, WhiteHandle, Renderer);
		}
		else if (SubPage == EOutpostMenuSubPage::Credits)
		{
			LayerId = PaintCreditsPanel(AllottedGeometry, Transform, OutDrawElements, LayerId, M, Cfg, Sub, Ink, InkBright, Gold, Dim, PanelBg, Border, Shadow, WhiteHandle, Renderer);
		}

		// 6. Footer (Main Menu emblem + version + controller prompt, or Escape Menu controller prompt)
		LayerId = PaintFooter(AllottedGeometry, Transform, OutDrawElements, LayerId, M, Cfg, Sub, InkBright, Dim, Border, WhiteHandle, Renderer);

		// 7. Provisional display mode / resolution 15-second confirmation modal (above everything else)
		if (Settings && Settings->HasPendingVideoModeConfirm())
		{
			LayerId = PaintVideoConfirmOverlay(AllottedGeometry, Transform, OutDrawElements, LayerId, M, Settings, Ink, InkBright, Gold, Dim, PanelBg, Border, Shadow, WhiteHandle);
		}

		return LayerId;
	}

private:
	struct FLeftMenuItem
	{
		FName ActionId = NAME_None;
		FString Label;
		bool bIsBack = false;
		bool bIsCurrentTab = false;
	};

	TArray<FLeftMenuItem> BuildLeftList(const UOutpostMenuSubsystem* Sub) const
	{
		TArray<FLeftMenuItem> Items;
		if (!Sub)
		{
			return Items;
		}
		auto Add = [&](const TCHAR* Id, const FString& LocKey, const FString& Fallback, bool bBack = false, bool bCurrent = false)
		{
			FLeftMenuItem Item;
			Item.ActionId = FName(Id);
			Item.Label = OutpostMenuRules::GetLocalizedText(LocKey, Fallback).ToString();
			Item.bIsBack = bBack;
			Item.bIsCurrentTab = bCurrent;
			Items.Add(MoveTemp(Item));
		};

		if (SubPage == EOutpostMenuSubPage::Settings)
		{
			Add(TEXT("Display"),   TEXT("TabDisplay"),   TEXT("Display"),   false, ActiveSettingsTab == EOutpostSettingsTab::Display);
			Add(TEXT("Sound"),     TEXT("TabSound"),     TEXT("Sound"),     false, ActiveSettingsTab == EOutpostSettingsTab::Sound);
			Add(TEXT("Language"),  TEXT("TabLanguage"),  TEXT("Language"),  false, ActiveSettingsTab == EOutpostSettingsTab::Language);
			Add(TEXT("Controls"),  TEXT("TabControls"),  TEXT("Controls"),  false, ActiveSettingsTab == EOutpostSettingsTab::Controls);
			Add(TEXT("Interface"), TEXT("TabInterface"), TEXT("Interface"), false, ActiveSettingsTab == EOutpostSettingsTab::Interface);
			Add(TEXT("Comfort"),   TEXT("TabComfort"),   TEXT("Comfort"),   false, ActiveSettingsTab == EOutpostSettingsTab::Comfort);
			Add(TEXT("Back"),      TEXT("Back"),         TEXT("Back"),      true,  false);
			return Items;
		}
		if (SubPage == EOutpostMenuSubPage::Credits)
		{
			Add(TEXT("Back"), TEXT("Back"), TEXT("Back"), true, false);
			return Items;
		}
		if (Sub->GetScreen() == EOutpostMenuScreen::MainMenu)
		{
			TArray<FName> MainIds;
			TArray<FString> MainLabels;
			OutpostMenuRules::BuildMainMenuActions(Sub->HasExistingSaveForMainMenu(), MainIds, MainLabels);
			for (int32 i = 0; i < MainIds.Num() && i < MainLabels.Num(); ++i)
			{
				FLeftMenuItem Item;
				Item.ActionId = MainIds[i];
				Item.Label = MainLabels[i];
				Items.Add(MoveTemp(Item));
			}
			return Items;
		}

		// Escape menu: game keeps running; "Edit interface" is omitted until the feature exists.
		Add(TEXT("Resume"),   TEXT("Resume"),   TEXT("Resume"));
		if (Sub->IsLocalPlayerInParty())
		{
			Add(TEXT("LeaveParty"), TEXT("LeaveParty"), TEXT("Leave party"));
		}
		Add(TEXT("Settings"), TEXT("Settings"), TEXT("Settings"));
		Add(TEXT("Unstuck"),  TEXT("Unstuck"),  TEXT("Unstuck"));
		Add(TEXT("MainMenu"), TEXT("MainMenu"), TEXT("Main menu"));
		Add(TEXT("QuitGame"), TEXT("QuitGame"), TEXT("Quit game"));
		return Items;
	}

	TArray<FMenuSettingRow> BuildSettingsRows(const UOutpostSettings* Settings) const
	{
		TArray<FMenuSettingRow> Rows;
		if (!Settings || !ConfigPtr)
		{
			return Rows;
		}
		const FOutpostSettingsData& D = Settings->GetData();
		auto Loc = [](const TCHAR* Key, const TCHAR* Fallback) -> FString
		{
			return OutpostMenuRules::GetLocalizedText(Key, Fallback).ToString();
		};
		auto AddChoice = [&](const TCHAR* Id, const FString& Label, const FString& ValueText, const FString& Hint = FString())
		{
			FMenuSettingRow R;
			R.Id = FName(Id);
			R.Label = Label;
			R.Hint = Hint;
			R.Type = EMenuSettingControlType::Choice;
			R.ValueText = ValueText;
			Rows.Add(MoveTemp(R));
		};
		auto AddToggle = [&](const TCHAR* Id, const FString& Label, bool bVal, const FString& Hint = FString())
		{
			FMenuSettingRow R;
			R.Id = FName(Id);
			R.Label = Label;
			R.Hint = Hint;
			R.Type = EMenuSettingControlType::Toggle;
			R.bBoolValue = bVal;
			R.ValueText = bVal ? Loc(TEXT("On"), TEXT("On")) : Loc(TEXT("Off"), TEXT("Off"));
			Rows.Add(MoveTemp(R));
		};
		auto AddSlider = [&](const TCHAR* Id, const FString& Label, int32 Val, int32 MinV, int32 MaxV, int32 StepV, const FString& Unit = FString(), const FString& Hint = FString())
		{
			FMenuSettingRow R;
			R.Id = FName(Id);
			R.Label = Label;
			R.Hint = Hint;
			R.Type = EMenuSettingControlType::Slider;
			R.IntValue = Val;
			R.MinValue = MinV;
			R.MaxValue = MaxV;
			R.StepValue = StepV;
			R.UnitSuffix = Unit;
			R.ValueText = FString::Printf(TEXT("%d%s"), Val, *Unit);
			Rows.Add(MoveTemp(R));
		};

		switch (ActiveSettingsTab)
		{
		case EOutpostSettingsTab::Display:
		{
			const bool bGerman = D.TextLanguage.StartsWith(TEXT("de"), ESearchCase::IgnoreCase);
			const FString ModeText = D.ScreenMode == 1 ? Loc(TEXT("OptFullscreen"), TEXT("Fullscreen"))
				: (D.ScreenMode == 2 ? Loc(TEXT("OptWindowed"), TEXT("Window")) : Loc(TEXT("OptBorderless"), TEXT("Borderless")));
			AddChoice(TEXT("ScreenMode"), Loc(TEXT("SetScreenMode"), TEXT("Screen mode")), ModeText,
				Loc(TEXT("HintScreenMode"), TEXT("Switches between borderless window, exclusive fullscreen and movable window.")));
			AddChoice(TEXT("Resolution"), Loc(TEXT("SetResolution"), TEXT("Resolution")), FString::Printf(TEXT("%d x %d"), D.ResolutionX, D.ResolutionY),
				Loc(TEXT("HintResolution"), TEXT("Changes image sharpness and pixel count on your screen.")));
			const FString QualText = D.QualityLevel == 0 ? Loc(TEXT("OptLow"), TEXT("Low"))
				: (D.QualityLevel == 1 ? Loc(TEXT("OptMedium"), TEXT("Medium"))
				: (D.QualityLevel == 2 ? Loc(TEXT("OptHigh"), TEXT("High")) : Loc(TEXT("OptVeryHigh"), TEXT("Very high"))));
			FString QualHint = Loc(TEXT("HintQuality"), TEXT("Sets lighting, shadows, foliage, effects, fog and inner resolution together."));
			if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(OwnerPtr.Get() ? OwnerPtr->GetGameInstance() : nullptr))
			{
				const FString TierSummary = Quality->GetTierSummaryText(D.QualityLevel, bGerman);
				if (!TierSummary.IsEmpty())
				{
					QualHint = TierSummary;
				}
			}
			AddChoice(TEXT("Quality"), Loc(TEXT("SetQuality"), TEXT("Quality")), QualText, QualHint);
			AddToggle(TEXT("AutoScale"), Loc(TEXT("SetAutoScale"), TEXT("Dynamic resolution")), D.bAutoResolutionScale,
				Loc(TEXT("HintAutoScale"), TEXT("Gently lowers inner resolution if frame time stays high for 20 s; never jumps mid-combat.")));
			const FString FpsText = D.FrameRateLimit <= 0 ? Loc(TEXT("None"), TEXT("None")) : FString::FromInt(D.FrameRateLimit);
			AddChoice(TEXT("FpsLimit"), Loc(TEXT("SetFpsLimit"), TEXT("Frame rate limit")), FpsText,
				Loc(TEXT("HintFpsLimit"), TEXT("Caps maximum frames per second to keep frame pacing steady and GPU cooler.")));
			AddToggle(TEXT("VSync"), Loc(TEXT("SetVSync"), TEXT("V-Sync")), D.bVSync,
				Loc(TEXT("HintVSync"), TEXT("Prevents horizontal screen tearing by syncing frames to your monitor.")));
			AddSlider(TEXT("Fov"), Loc(TEXT("SetFov"), TEXT("Field of view")), D.FieldOfView, 70, 110, 2, TEXT("\u00B0"),
				Loc(TEXT("HintFov"), TEXT("Widens or narrows how much of the battlefield you see to the sides.")));
			AddSlider(TEXT("Brightness"), Loc(TEXT("SetBrightness"), TEXT("Brightness")), D.Brightness, 0, 100, 5, FString(),
				Loc(TEXT("HintBrightness"), TEXT("Lightens or darkens shadows and dark interior halls.")));
			AddToggle(TEXT("MotionBlur"), Loc(TEXT("SetMotionBlur"), TEXT("Motion blur")), D.bMotionBlur,
				Loc(TEXT("HintMotionBlur"), TEXT("Softens fast camera turns and sprints with directional blur.")));
			break;
		}
		case EOutpostSettingsTab::Sound:
			AddSlider(TEXT("MasterVolume"), Loc(TEXT("SetMasterVolume"), TEXT("Master volume")), D.MasterVolume, 0, 100, 5, FString(),
				Loc(TEXT("HintMasterVolume"), TEXT("Scales all game sounds together.")));
			AddSlider(TEXT("SfxVolume"), Loc(TEXT("SetSfxVolume"), TEXT("Weapons and effects")), D.SfxVolume, 0, 100, 5, FString(),
				Loc(TEXT("HintSfxVolume"), TEXT("Controls shots, footsteps, enemy telegraphs and world sounds.")));
			AddSlider(TEXT("VoicesVolume"), Loc(TEXT("SetVoicesVolume"), TEXT("Voices")), D.VoicesVolume, 0, 100, 5, FString(),
				Loc(TEXT("HintVoicesVolume"), TEXT("Controls spoken radio calls and character dialogue.")));
			AddSlider(TEXT("MusicVolume"), Loc(TEXT("SetMusicVolume"), TEXT("Music")), D.MusicVolume, 0, 100, 5, FString(),
				Loc(TEXT("HintMusicVolume"), TEXT("Controls ambient zone soundscapes and music.")));
			AddSlider(TEXT("UiVolume"), Loc(TEXT("SetUiVolume"), TEXT("Interface")), D.UiVolume, 0, 100, 5, FString(),
				Loc(TEXT("HintUiVolume"), TEXT("Controls subtle clicks for menus, bag and quest updates.")));
			AddToggle(TEXT("MuteBg"), Loc(TEXT("SetMuteBackground"), TEXT("Mute in background")), D.bMuteInBackground,
				Loc(TEXT("HintMuteBackground"), TEXT("Silences the game while another window is in front.")));
			break;

		case EOutpostSettingsTab::Language:
		{
			const FString VoiceText = D.VoiceLanguage.Equals(TEXT("de"), ESearchCase::IgnoreCase) ? TEXT("Deutsch") : TEXT("English");
			AddChoice(TEXT("VoiceLang"), Loc(TEXT("SetVoicesLang"), TEXT("Voices")), VoiceText,
				Loc(TEXT("HintVoiceLang"), TEXT("Chooses the spoken language for dialogue and radio lines.")));
			AddToggle(TEXT("Subtitles"), Loc(TEXT("SetSubtitles"), TEXT("Subtitles")), D.bSubtitles,
				Loc(TEXT("HintSubtitles"), TEXT("Shows spoken lines with speaker name at the bottom of the screen.")));
			const FString SubSizeText = D.SubtitleSize == EOutpostSubtitleSize::Small ? Loc(TEXT("OptSmall"), TEXT("Small"))
				: (D.SubtitleSize == EOutpostSubtitleSize::Large ? Loc(TEXT("OptLarge"), TEXT("Large")) : Loc(TEXT("OptMedium"), TEXT("Medium")));
			AddChoice(TEXT("SubtitleSize"), Loc(TEXT("SetSubtitleSize"), TEXT("Subtitle size")), SubSizeText,
				Loc(TEXT("HintSubtitleSize"), TEXT("Changes subtitle text size between small, medium and large.")));
			break;
		}
		case EOutpostSettingsTab::Controls:
		{
			const bool bPad = (D.ActiveDevice == EOutpostInputDevice::Controller);
			AddChoice(TEXT("Device"), Loc(TEXT("SetDevice"), TEXT("Device")),
				bPad ? Loc(TEXT("OptController"), TEXT("Controller")) : Loc(TEXT("OptKeyboardMouse"), TEXT("Keyboard and mouse")),
				Loc(TEXT("HintDevice"), TEXT("Switches which input device's sensitivity and bindings are shown below.")));
			if (!bPad)
			{
				AddSlider(TEXT("MouseSens"), Loc(TEXT("SetMouseSens"), TEXT("Mouse sensitivity")), D.MouseSensitivity, 1, 100, 5, FString(),
					Loc(TEXT("HintMouseSens"), TEXT("Controls how fast the view turns when moving the mouse.")));
				AddSlider(TEXT("MouseAimSens"), Loc(TEXT("SetAimSens"), TEXT("Sensitivity while aiming")), D.MouseAimSensitivity, 1, 100, 5, FString(),
					Loc(TEXT("HintAimSens"), TEXT("Controls turning speed while aiming down sights.")));
				AddToggle(TEXT("InvertMouse"), Loc(TEXT("SetInvertMouse"), TEXT("Invert mouse")), D.bInvertMouseY,
					Loc(TEXT("HintInvertMouse"), TEXT("Reverses up and down vertical camera movement.")));
			}
			else
			{
				AddSlider(TEXT("StickSens"), Loc(TEXT("SetStickSens"), TEXT("Stick sensitivity")), D.StickSensitivity, 1, 100, 5, FString(),
					Loc(TEXT("HintStickSens"), TEXT("Controls how fast the camera turns with the right stick.")));
				AddSlider(TEXT("StickAimSens"), Loc(TEXT("SetAimSens"), TEXT("Sensitivity while aiming")), D.StickAimSensitivity, 1, 100, 5, FString(),
					Loc(TEXT("HintAimSens"), TEXT("Controls turning speed while aiming down sights.")));
				const FString AssistText = D.AimAssist == EOutpostAimAssistMode::Off ? Loc(TEXT("Off"), TEXT("Off"))
					: (D.AimAssist == EOutpostAimAssistMode::Medium ? Loc(TEXT("OptMedium"), TEXT("Medium")) : Loc(TEXT("OptLight"), TEXT("Light")));
				AddChoice(TEXT("AimAssist"), Loc(TEXT("SetAimAssist"), TEXT("Aim assist")), AssistText,
					Loc(TEXT("HintAimAssist"), TEXT("Gently slows controller aim when crossing an enemy.")));
				AddToggle(TEXT("Vibration"), Loc(TEXT("SetVibration"), TEXT("Vibration")), D.bVibration,
					Loc(TEXT("HintVibration"), TEXT("Enables controller rumble for shots, hits and landings.")));
				const FString BtnStyleText = D.ButtonLabels == EOutpostButtonLabelStyle::Letters ? Loc(TEXT("OptLetters"), TEXT("Letters"))
					: (D.ButtonLabels == EOutpostButtonLabelStyle::Shapes ? Loc(TEXT("OptShapes"), TEXT("Shapes")) : Loc(TEXT("OptAutomatic"), TEXT("Automatic")));
				AddChoice(TEXT("ButtonLabels"), Loc(TEXT("SetButtonLabels"), TEXT("Button labels")), BtnStyleText,
					Loc(TEXT("HintButtonLabels"), TEXT("Chooses letter (A/B/X/Y) or shape symbols on controller prompts.")));
			}
			break;
		}
		case EOutpostSettingsTab::Interface:
		{
			const FString LayoutText = D.HudVariant.Equals(TEXT("bar"), ESearchCase::IgnoreCase)
				? Loc(TEXT("OptHudStrip"), TEXT("Strip"))
				: Loc(TEXT("OptHudLine"), TEXT("Line"));
			AddChoice(TEXT("HudLayout"), Loc(TEXT("SetHudLayout"), TEXT("Layout")), LayoutText,
				Loc(TEXT("HintHudLayout"), TEXT("Switches the combat HUD between slim line and classic bar style.")));
			const FString AmmoText = D.HudAmmoMode.Equals(TEXT("number"), ESearchCase::IgnoreCase)
				? Loc(TEXT("OptAmmoNumber"), TEXT("Number"))
				: (D.HudAmmoMode.Equals(TEXT("bars"), ESearchCase::IgnoreCase)
					? Loc(TEXT("OptAmmoMarks"), TEXT("Marks"))
					: Loc(TEXT("OptAmmoBoth"), TEXT("Number and marks")));
			AddChoice(TEXT("HudAmmo"), Loc(TEXT("SetAmmoMode"), TEXT("Ammo")), AmmoText,
				Loc(TEXT("HintAmmoMode"), TEXT("Shows magazine count as numbers, marks or both.")));
			const FString VisText = D.HudCombatVisibility == EOutpostHudCombatVisibility::Everything
				? Loc(TEXT("OptEverything"), TEXT("Everything"))
				: Loc(TEXT("OptEssentials"), TEXT("Essentials"));
			AddChoice(TEXT("HudVisibility"), Loc(TEXT("SetShownInCombat"), TEXT("Shown in combat")), VisText,
				Loc(TEXT("HintShownInCombat"), TEXT("Hides secondary HUD elements during fights or keeps everything visible.")));
			const FString DmgText = D.DamageNumbers == EOutpostDamageNumberMode::All ? Loc(TEXT("OptAll"), TEXT("All"))
				: (D.DamageNumbers == EOutpostDamageNumberMode::None ? Loc(TEXT("None"), TEXT("None")) : Loc(TEXT("OptCritOnly"), TEXT("Critical only")));
			AddChoice(TEXT("DamageNumbers"), Loc(TEXT("SetDamageNumbers"), TEXT("Damage numbers")), DmgText,
				Loc(TEXT("HintDamageNumbers"), TEXT("Shows all hit damage numbers, critical weakspot hits only, or none.")));
			AddSlider(TEXT("HudScale"), Loc(TEXT("SetInterfaceSize"), TEXT("Interface size")), D.InterfaceSizePercent, 75, 150, 5, TEXT("%"),
				Loc(TEXT("HintInterfaceSize"), TEXT("Scales the combat HUD elements larger or smaller on screen.")));
			AddToggle(TEXT("StreamMode"), Loc(TEXT("SetStreamMode"), TEXT("Stream mode")), D.bStreamMode, Loc(TEXT("HintStreamMode"), TEXT("Hides the names and chat of other players")));
			AddToggle(TEXT("ControlHints"), Loc(TEXT("SetControlHints"), TEXT("Control hints")), D.bShowControlHints, Loc(TEXT("HintControlHints"), TEXT("Shows brief one-time control prompts for new actions.")));
			AddToggle(TEXT("DeclinePartyInvites"), Loc(TEXT("SetDeclinePartyInvites"), TEXT("Decline party invites")), D.bDeclinePartyInvites, Loc(TEXT("HintDeclinePartyInvites"), TEXT("Automatically rejects incoming party invitations.")));
			break;
		}
		case EOutpostSettingsTab::Comfort:
		{
			AddSlider(TEXT("CameraShake"), Loc(TEXT("SetCameraShake"), TEXT("Camera shake")), D.CameraShake, 0, 100, 5, FString(),
				Loc(TEXT("HintCameraShakeF4"), TEXT("Quick toggle in-game with F4")));
			AddToggle(TEXT("FewerFlashes"), Loc(TEXT("SetFewerFlashes"), TEXT("Fewer flashes")), D.bFewerFlashes,
				Loc(TEXT("HintFewerFlashes"), TEXT("Also stops menu animations and floating sparks")));
			AddChoice(TEXT("HitEffects"), Loc(TEXT("SetHitEffects"), TEXT("Hit effects")),
				D.bReducedHitEffects ? Loc(TEXT("OptReduced"), TEXT("Reduced")) : Loc(TEXT("OptFull"), TEXT("Full")),
				Loc(TEXT("HintHitEffects"), TEXT("Reduces bright muzzle and hit flashes during firefights.")));
			const FString ColText = D.ColorBlindMode == EOutpostColorBlindMode::RedGreen ? Loc(TEXT("OptRedGreen"), TEXT("Red-green"))
				: (D.ColorBlindMode == EOutpostColorBlindMode::BlueYellow ? Loc(TEXT("OptBlueYellow"), TEXT("Blue-yellow")) : Loc(TEXT("OptStandard"), TEXT("Standard")));
			AddChoice(TEXT("Colours"), Loc(TEXT("SetColours"), TEXT("Colours")), ColText,
				Loc(TEXT("HintColours"), TEXT("Shifts game and HUD colours for red-green or blue-yellow colour vision.")));
			AddToggle(TEXT("StrongOutlines"), Loc(TEXT("SetStrongOutlines"), TEXT("Strong text outlines")), D.bStrongTextOutlines,
				Loc(TEXT("HintStrongOutlines"), TEXT("Adds heavier dark outlines and contrast backing behind HUD text.")));
			AddToggle(TEXT("HoldSprint"), Loc(TEXT("SetHoldSprint"), TEXT("Hold to sprint")), D.bHoldToSprint,
				Loc(TEXT("HintHoldSprint"), TEXT("Hold the sprint key to run, or press once to toggle sprinting.")));
			// Reserved slot for camera perspective setting once decided (intentionally hidden until finalized).
			break;
		}
		default:
			break;
		}
		return Rows;
	}

	int32 GetRightPanelItemCount(const UOutpostSettings* Settings) const
	{
		const int32 RowCount = BuildSettingsRows(Settings).Num();
		int32 ExtraCount = 0;
		if (ActiveSettingsTab == EOutpostSettingsTab::Controls && Settings)
		{
			const TArray<FOutpostActionBinding>& List = (Settings->GetData().ActiveDevice == EOutpostInputDevice::Controller)
				? Settings->GetData().GamepadBindings
				: Settings->GetData().KeyBindings;
			ExtraCount = List.Num();
		}
		else if (ActiveSettingsTab == EOutpostSettingsTab::Language && ConfigPtr)
		{
			ExtraCount = ConfigPtr->Languages.Num();
		}
		// +1 for the Reset button at the bottom of the panel.
		return RowCount + ExtraCount + 1;
	}

	void SelectSettingsTab(EOutpostSettingsTab NewTab)
	{
		ActiveSettingsTab = NewTab;
		SelectedListIndex = static_cast<int32>(NewTab);
		FocusedPanelItem = 0;
		PanelScrollOffset = 0.f;
		WaitingBindIndex = INDEX_NONE;
		DraggingSliderIndex = INDEX_NONE;
		SetStatus(FString());
	}

	void Navigate(EMenuNavDir Dir)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub)
		{
			return;
		}
		const UOutpostSettings* Settings = Sub->GetSettings();

		// Inline confirmation dialog (Left/Right toggles Stay <-> Confirm)
		if (FocusZone == EMenuFocusZone::ConfirmInline && ConfirmKind != EMenuConfirmKind::None)
		{
			if (Dir == EMenuNavDir::Left || Dir == EMenuNavDir::Right)
			{
				ConfirmChoice = 1 - ConfirmChoice;
			}
			return;
		}

		// Left navigation list
		if (FocusZone == EMenuFocusZone::LeftList)
		{
			if (SubPage == EOutpostMenuSubPage::Credits && (Dir == EMenuNavDir::Up || Dir == EMenuNavDir::Down))
			{
				PanelScrollOffset = FMath::Clamp(PanelScrollOffset + (Dir == EMenuNavDir::Down ? 110.f : -110.f), 0.f, CachedMaxScroll);
				return;
			}
			const TArray<FLeftMenuItem> Items = BuildLeftList(Sub);
			if (Items.IsEmpty())
			{
				return;
			}
			if (Dir == EMenuNavDir::Up)
			{
				SelectedListIndex = (SelectedListIndex + Items.Num() - 1) % Items.Num();
			}
			else if (Dir == EMenuNavDir::Down)
			{
				SelectedListIndex = (SelectedListIndex + 1) % Items.Num();
			}
			else if (Dir == EMenuNavDir::Right && SubPage == EOutpostMenuSubPage::Settings)
			{
				if (SelectedListIndex < static_cast<int32>(EOutpostSettingsTab::Count))
				{
					SelectSettingsTab(static_cast<EOutpostSettingsTab>(SelectedListIndex));
				}
				FocusZone = EMenuFocusZone::RightPanel;
				FocusedPanelItem = 0;
			}
			return;
		}

		// Right panel navigation (rows, 2-column bindings grid, 3-column language grid, Reset button)
		if (FocusZone == EMenuFocusZone::RightPanel && SubPage == EOutpostMenuSubPage::Settings && Settings)
		{
			const TArray<FMenuSettingRow> Rows = BuildSettingsRows(Settings);
			const int32 RowCount = Rows.Num();
			const int32 TotalCount = GetRightPanelItemCount(Settings);
			const int32 ResetIndex = TotalCount - 1;
			const bool bInBindingsGrid = (ActiveSettingsTab == EOutpostSettingsTab::Controls && FocusedPanelItem >= RowCount && FocusedPanelItem < ResetIndex);
			const bool bInLangGrid = (ActiveSettingsTab == EOutpostSettingsTab::Language && FocusedPanelItem >= RowCount && FocusedPanelItem < ResetIndex);
			const int32 GridCols = bInBindingsGrid ? 2 : (bInLangGrid ? 3 : 1);

			if (Dir == EMenuNavDir::Down)
			{
				if (GridCols > 1)
				{
					const int32 Next = FocusedPanelItem + GridCols;
					FocusedPanelItem = (Next < ResetIndex) ? Next : ResetIndex;
				}
				else
				{
					FocusedPanelItem = FMath::Min(ResetIndex, FocusedPanelItem + 1);
				}
				EnsureFocusedPanelItemVisible();
			}
			else if (Dir == EMenuNavDir::Up)
			{
				if (FocusedPanelItem == ResetIndex && ResetIndex > RowCount)
				{
					FocusedPanelItem = ResetIndex - 1;
				}
				else if (GridCols > 1)
				{
					const int32 GridIdx = FocusedPanelItem - RowCount;
					FocusedPanelItem = (GridIdx >= GridCols) ? (FocusedPanelItem - GridCols) : FMath::Max(0, RowCount - 1);
				}
				else
				{
					FocusedPanelItem = FMath::Max(0, FocusedPanelItem - 1);
				}
				EnsureFocusedPanelItemVisible();
			}
			else if (Dir == EMenuNavDir::Left)
			{
				if (GridCols > 1)
				{
					const int32 GridIdx = FocusedPanelItem - RowCount;
					if (GridIdx % GridCols > 0)
					{
						FocusedPanelItem--;
					}
					else
					{
						FocusZone = EMenuFocusZone::LeftList;
						SelectedListIndex = static_cast<int32>(ActiveSettingsTab);
					}
				}
				else if (FocusedPanelItem < RowCount)
				{
					AdjustSettingRow(FocusedPanelItem, -1);
				}
				else
				{
					FocusZone = EMenuFocusZone::LeftList;
					SelectedListIndex = static_cast<int32>(ActiveSettingsTab);
				}
			}
			else if (Dir == EMenuNavDir::Right)
			{
				if (GridCols > 1)
				{
					const int32 GridIdx = FocusedPanelItem - RowCount;
					if ((GridIdx % GridCols) < GridCols - 1 && FocusedPanelItem + 1 < ResetIndex)
					{
						FocusedPanelItem++;
					}
				}
				else if (FocusedPanelItem < RowCount)
				{
					AdjustSettingRow(FocusedPanelItem, 1);
				}
			}
		}
	}

	void EnsureFocusedPanelItemVisible()
	{
		if (!CachedPanelHitRects.IsValidIndex(FocusedPanelItem) || CachedScrollViewportRect.Height <= 1.f)
		{
			return;
		}
		const FOutpostMenuRect& Item = CachedPanelHitRects[FocusedPanelItem];
		if (Item.Top < CachedScrollViewportRect.Top)
		{
			PanelScrollOffset = FMath::Max(0.f, PanelScrollOffset - (CachedScrollViewportRect.Top - Item.Top) - 16.f);
		}
		else if (Item.Bottom() > CachedScrollViewportRect.Bottom())
		{
			PanelScrollOffset = FMath::Min(CachedMaxScroll, PanelScrollOffset + (Item.Bottom() - CachedScrollViewportRect.Bottom()) + 16.f);
		}
	}

	void HandleBackAction()
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub)
		{
			return;
		}
		if (WaitingBindIndex != INDEX_NONE)
		{
			WaitingBindIndex = INDEX_NONE;
			HeldGamepadModifier = EKeys::Invalid;
			SetStatus(FString());
			return;
		}
		if (ConfirmKind != EMenuConfirmKind::None)
		{
			ConfirmKind = EMenuConfirmKind::None;
			FocusZone = EMenuFocusZone::LeftList;
			return;
		}
		if (SubPage != EOutpostMenuSubPage::None)
		{
			const EOutpostMenuSubPage Prev = SubPage;
			SubPage = EOutpostMenuSubPage::None;
			FocusZone = EMenuFocusZone::LeftList;
			PanelScrollOffset = 0.f;
			SetStatus(FString());
			const TArray<FLeftMenuItem> Items = BuildLeftList(Sub);
			const FName Target = (Prev == EOutpostMenuSubPage::Settings) ? FName(TEXT("Settings")) : FName(TEXT("Credits"));
			SelectedListIndex = 0;
			for (int32 i = 0; i < Items.Num(); ++i)
			{
				if (Items[i].ActionId == Target)
				{
					SelectedListIndex = i;
					break;
				}
			}
			return;
		}
		if (Sub->GetScreen() == EOutpostMenuScreen::EscapeMenu)
		{
			Sub->CloseMenu();
		}
	}

	void ActivateFocusedItem()
	{
		UOutpostAudio::PlayUi(OwnerPtr.Get(), FName(TEXT("ui_click")));
		if (FocusZone == EMenuFocusZone::ConfirmInline && ConfirmKind != EMenuConfirmKind::None)
		{
			if (ConfirmChoice == 1)
			{
				ExecuteConfirmYes();
			}
			else
			{
				ConfirmKind = EMenuConfirmKind::None;
				FocusZone = EMenuFocusZone::LeftList;
			}
			return;
		}
		if (FocusZone == EMenuFocusZone::LeftList)
		{
			ActivateLeftListItem(SelectedListIndex);
			return;
		}
		if (FocusZone == EMenuFocusZone::RightPanel && SubPage == EOutpostMenuSubPage::Settings)
		{
			ActivateRightPanelItem(FocusedPanelItem);
		}
	}

	void ActivateLeftListItem(int32 Index)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		if (!Sub)
		{
			return;
		}
		const TArray<FLeftMenuItem> Items = BuildLeftList(Sub);
		if (!Items.IsValidIndex(Index))
		{
			return;
		}
		const FName Act = Items[Index].ActionId;
		if (Act == TEXT("Back"))
		{
			HandleBackAction();
			return;
		}
		if (SubPage == EOutpostMenuSubPage::Settings)
		{
			if (Act == TEXT("Display"))        SelectSettingsTab(EOutpostSettingsTab::Display);
			else if (Act == TEXT("Sound"))     SelectSettingsTab(EOutpostSettingsTab::Sound);
			else if (Act == TEXT("Language"))  SelectSettingsTab(EOutpostSettingsTab::Language);
			else if (Act == TEXT("Controls"))  SelectSettingsTab(EOutpostSettingsTab::Controls);
			else if (Act == TEXT("Interface")) SelectSettingsTab(EOutpostSettingsTab::Interface);
			else if (Act == TEXT("Comfort"))   SelectSettingsTab(EOutpostSettingsTab::Comfort);
			return;
		}

		ConfirmKind = EMenuConfirmKind::None;
		if (Act == TEXT("Play"))
		{
			Sub->PlayRequested();
		}
		else if (Act == TEXT("NewGame"))
		{
			ConfirmKind = EMenuConfirmKind::NewGame;
			ConfirmChoice = 0;
			FocusZone = EMenuFocusZone::ConfirmInline;
		}
		else if (Act == TEXT("Resume"))
		{
			Sub->CloseMenu();
		}
		else if (Act == TEXT("LeaveParty"))
		{
			Sub->LeavePartyRequested();
		}
		else if (Act == TEXT("Settings"))
		{
			SubPage = EOutpostMenuSubPage::Settings;
			SelectSettingsTab(ActiveSettingsTab);
			FocusZone = EMenuFocusZone::LeftList;
		}
		else if (Act == TEXT("Credits"))
		{
			SubPage = EOutpostMenuSubPage::Credits;
			SelectedListIndex = 0;
			PanelScrollOffset = 0.f;
			FocusZone = EMenuFocusZone::LeftList;
		}
		else if (Act == TEXT("Unstuck"))
		{
			ConfirmKind = EMenuConfirmKind::Unstuck;
			ConfirmChoice = 0;
			FocusZone = EMenuFocusZone::ConfirmInline;
		}
		else if (Act == TEXT("MainMenu"))
		{
			ConfirmKind = EMenuConfirmKind::MainMenu;
			ConfirmChoice = 0;
			FocusZone = EMenuFocusZone::ConfirmInline;
		}
		else if (Act == TEXT("QuitGame"))
		{
			ConfirmKind = EMenuConfirmKind::QuitGame;
			ConfirmChoice = 0;
			FocusZone = EMenuFocusZone::ConfirmInline;
		}
		else if (Act == TEXT("Quit"))
		{
			ConfirmKind = EMenuConfirmKind::QuitMain;
			ConfirmChoice = 0;
			FocusZone = EMenuFocusZone::ConfirmInline;
		}
	}

	void ExecuteConfirmYes()
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		const EMenuConfirmKind Pending = ConfirmKind;
		ConfirmKind = EMenuConfirmKind::None;
		FocusZone = EMenuFocusZone::LeftList;
		if (!Sub)
		{
			return;
		}
		switch (Pending)
		{
		case EMenuConfirmKind::NewGame:
			Sub->NewGameRequested();
			break;
		case EMenuConfirmKind::Unstuck:
			Sub->RequestUnstuck();
			break;
		case EMenuConfirmKind::MainMenu:
			Sub->ReturnToMainMenuRequested();
			break;
		case EMenuConfirmKind::QuitGame:
		case EMenuConfirmKind::QuitMain:
			Sub->QuitGameRequested();
			break;
		default:
			break;
		}
	}

	void ActivateRightPanelItem(int32 ItemIndex)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		UOutpostSettings* Settings = Sub ? Sub->GetSettings() : nullptr;
		if (!Settings || !ConfigPtr)
		{
			return;
		}
		const TArray<FMenuSettingRow> Rows = BuildSettingsRows(Settings);
		const int32 RowCount = Rows.Num();
		const int32 TotalCount = GetRightPanelItemCount(Settings);
		const int32 ResetIndex = TotalCount - 1;

		if (ItemIndex == ResetIndex)
		{
			ResetCurrentTab();
			return;
		}
		if (ItemIndex < RowCount)
		{
			AdjustSettingRow(ItemIndex, 1);
			return;
		}
		if (ActiveSettingsTab == EOutpostSettingsTab::Controls)
		{
			const int32 BindIdx = ItemIndex - RowCount;
			const bool bPad = (Settings->GetData().ActiveDevice == EOutpostInputDevice::Controller);
			const TArray<FOutpostActionBinding>& List = bPad ? Settings->GetData().GamepadBindings : Settings->GetData().KeyBindings;
			if (List.IsValidIndex(BindIdx))
			{
				WaitingBindIndex = BindIdx;
				WaitingBindStartTime = FPlatformTime::Seconds();
				HeldGamepadModifier = EKeys::Invalid;
				SetStatus(bPad ? FString() : OutpostMenuRules::GetLocalizedText(TEXT("EscKeepsOldKey"), TEXT("Esc keeps the old key, Backspace clears")).ToString(), 30.f);
			}
			return;
		}
		if (ActiveSettingsTab == EOutpostSettingsTab::Language)
		{
			const int32 LangIdx = ItemIndex - RowCount;
			if (ConfigPtr->Languages.IsValidIndex(LangIdx))
			{
				Settings->MutableData().TextLanguage = ConfigPtr->Languages[LangIdx].Code;
				Settings->ApplyAndSave(false);
			}
		}
	}

	void AdjustSettingRow(int32 RowIndex, int32 Delta)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		UOutpostSettings* Settings = Sub ? Sub->GetSettings() : nullptr;
		if (!Settings || !ConfigPtr)
		{
			return;
		}
		const TArray<FMenuSettingRow> Rows = BuildSettingsRows(Settings);
		if (!Rows.IsValidIndex(RowIndex))
		{
			return;
		}
		const FName Id = Rows[RowIndex].Id;
		FOutpostSettingsData& D = Settings->MutableData();

		// Screen mode and resolution apply provisionally and require 15-second confirmation before persisting.
		if (Id == TEXT("ScreenMode"))
		{
			const int32 NextMode = (D.ScreenMode + Delta + 3) % 3;
			VideoConfirmChoice = 0;
			Settings->ApplyVideoModeForConfirmation(NextMode, D.ResolutionX, D.ResolutionY);
			return;
		}
		if (Id == TEXT("Resolution") && !ConfigPtr->Resolutions.IsEmpty())
		{
			int32 Cur = 0;
			for (int32 i = 0; i < ConfigPtr->Resolutions.Num(); ++i)
			{
				if (ConfigPtr->Resolutions[i].Width == D.ResolutionX && ConfigPtr->Resolutions[i].Height == D.ResolutionY)
				{
					Cur = i;
					break;
				}
			}
			const int32 Next = (Cur + Delta + ConfigPtr->Resolutions.Num()) % ConfigPtr->Resolutions.Num();
			VideoConfirmChoice = 0;
			Settings->ApplyVideoModeForConfirmation(D.ScreenMode, ConfigPtr->Resolutions[Next].Width, ConfigPtr->Resolutions[Next].Height);
			return;
		}

		if (Id == TEXT("Quality")) { D.QualityLevel = (D.QualityLevel + Delta + 4) % 4; }
		else if (Id == TEXT("AutoScale")) { D.bAutoResolutionScale = !D.bAutoResolutionScale; }
		else if (Id == TEXT("FpsLimit"))
		{
			static const int32 Limits[] = { 30, 60, 120, 144, 0 };
			int32 Cur = 2;
			for (int32 i = 0; i < 5; ++i) { if (Limits[i] == D.FrameRateLimit) { Cur = i; break; } }
			D.FrameRateLimit = Limits[(Cur + Delta + 5) % 5];
		}
		else if (Id == TEXT("VSync")) { D.bVSync = !D.bVSync; }
		else if (Id == TEXT("Fov")) { D.FieldOfView = FMath::Clamp(D.FieldOfView + Delta * 2, 70, 110); }
		else if (Id == TEXT("Brightness")) { D.Brightness = FMath::Clamp(D.Brightness + Delta * 5, 0, 100); }
		else if (Id == TEXT("MotionBlur")) { D.bMotionBlur = !D.bMotionBlur; }
		else if (Id == TEXT("MasterVolume")) { D.MasterVolume = FMath::Clamp(D.MasterVolume + Delta * 5, 0, 100); }
		else if (Id == TEXT("SfxVolume")) { D.SfxVolume = FMath::Clamp(D.SfxVolume + Delta * 5, 0, 100); }
		else if (Id == TEXT("VoicesVolume")) { D.VoicesVolume = FMath::Clamp(D.VoicesVolume + Delta * 5, 0, 100); }
		else if (Id == TEXT("MusicVolume")) { D.MusicVolume = FMath::Clamp(D.MusicVolume + Delta * 5, 0, 100); }
		else if (Id == TEXT("UiVolume")) { D.UiVolume = FMath::Clamp(D.UiVolume + Delta * 5, 0, 100); }
		else if (Id == TEXT("MuteBg")) { D.bMuteInBackground = !D.bMuteInBackground; }
		else if (Id == TEXT("VoiceLang")) { D.VoiceLanguage = D.VoiceLanguage.Equals(TEXT("de"), ESearchCase::IgnoreCase) ? TEXT("en") : TEXT("de"); }
		else if (Id == TEXT("Subtitles")) { D.bSubtitles = !D.bSubtitles; }
		else if (Id == TEXT("SubtitleSize")) { D.SubtitleSize = static_cast<EOutpostSubtitleSize>((static_cast<int32>(D.SubtitleSize) + Delta + 3) % 3); }
		else if (Id == TEXT("Device"))
		{
			D.ActiveDevice = (D.ActiveDevice == EOutpostInputDevice::Controller) ? EOutpostInputDevice::KeyboardMouse : EOutpostInputDevice::Controller;
			WaitingBindIndex = INDEX_NONE;
		}
		else if (Id == TEXT("MouseSens")) { D.MouseSensitivity = FMath::Clamp(D.MouseSensitivity + Delta * 5, 1, 100); }
		else if (Id == TEXT("MouseAimSens")) { D.MouseAimSensitivity = FMath::Clamp(D.MouseAimSensitivity + Delta * 5, 1, 100); }
		else if (Id == TEXT("InvertMouse")) { D.bInvertMouseY = !D.bInvertMouseY; }
		else if (Id == TEXT("StickSens")) { D.StickSensitivity = FMath::Clamp(D.StickSensitivity + Delta * 5, 1, 100); }
		else if (Id == TEXT("StickAimSens")) { D.StickAimSensitivity = FMath::Clamp(D.StickAimSensitivity + Delta * 5, 1, 100); }
		else if (Id == TEXT("AimAssist")) { D.AimAssist = static_cast<EOutpostAimAssistMode>((static_cast<int32>(D.AimAssist) + Delta + 3) % 3); }
		else if (Id == TEXT("Vibration")) { D.bVibration = !D.bVibration; }
		else if (Id == TEXT("ButtonLabels")) { D.ButtonLabels = static_cast<EOutpostButtonLabelStyle>((static_cast<int32>(D.ButtonLabels) + Delta + 3) % 3); }
		else if (Id == TEXT("HudLayout")) { D.HudVariant = D.HudVariant.Equals(TEXT("bar"), ESearchCase::IgnoreCase) ? TEXT("line") : TEXT("bar"); }
		else if (Id == TEXT("HudAmmo"))
		{
			static const TCHAR* Modes[] = { TEXT("both"), TEXT("number"), TEXT("bars") };
			int32 Cur = D.HudAmmoMode.Equals(TEXT("number"), ESearchCase::IgnoreCase) ? 1 : (D.HudAmmoMode.Equals(TEXT("bars"), ESearchCase::IgnoreCase) ? 2 : 0);
			D.HudAmmoMode = Modes[(Cur + Delta + 3) % 3];
		}
		else if (Id == TEXT("HudVisibility")) { D.HudCombatVisibility = (D.HudCombatVisibility == EOutpostHudCombatVisibility::Essentials) ? EOutpostHudCombatVisibility::Everything : EOutpostHudCombatVisibility::Essentials; }
		else if (Id == TEXT("DamageNumbers")) { D.DamageNumbers = static_cast<EOutpostDamageNumberMode>((static_cast<int32>(D.DamageNumbers) + Delta + 3) % 3); }
		else if (Id == TEXT("HudScale")) { D.InterfaceSizePercent = FMath::Clamp(D.InterfaceSizePercent + Delta * 5, 75, 150); }
		else if (Id == TEXT("StreamMode")) { D.bStreamMode = !D.bStreamMode; }
		else if (Id == TEXT("ControlHints")) { D.bShowControlHints = !D.bShowControlHints; }
		else if (Id == TEXT("DeclinePartyInvites")) { D.bDeclinePartyInvites = !D.bDeclinePartyInvites; }
		else if (Id == TEXT("CameraShake")) { D.CameraShake = FMath::Clamp(D.CameraShake + Delta * 5, 0, 100); }
		else if (Id == TEXT("FewerFlashes")) { D.bFewerFlashes = !D.bFewerFlashes; }
		else if (Id == TEXT("HitEffects")) { D.bReducedHitEffects = !D.bReducedHitEffects; }
		else if (Id == TEXT("Colours")) { D.ColorBlindMode = static_cast<EOutpostColorBlindMode>((static_cast<int32>(D.ColorBlindMode) + Delta + 3) % 3); }
		else if (Id == TEXT("StrongOutlines")) { D.bStrongTextOutlines = !D.bStrongTextOutlines; }
		else if (Id == TEXT("HoldSprint")) { D.bHoldToSprint = !D.bHoldToSprint; }

		Settings->ApplyAndSave(false);
	}

	void ApplySliderAtX(int32 RowIndex, float LocalX)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		UOutpostSettings* Settings = Sub ? Sub->GetSettings() : nullptr;
		if (!Settings || !CachedSliderTrackRects.IsValidIndex(RowIndex))
		{
			return;
		}
		const FOutpostMenuRect& Track = CachedSliderTrackRects[RowIndex];
		if (Track.Width <= 1.f)
		{
			return;
		}
		const TArray<FMenuSettingRow> Rows = BuildSettingsRows(Settings);
		if (!Rows.IsValidIndex(RowIndex) || Rows[RowIndex].Type != EMenuSettingControlType::Slider)
		{
			return;
		}
		const float Frac = FMath::Clamp((LocalX - Track.Left) / Track.Width, 0.f, 1.f);
		const int32 Val = FMath::RoundToInt(FMath::Lerp(static_cast<float>(Rows[RowIndex].MinValue), static_cast<float>(Rows[RowIndex].MaxValue), Frac));
		FOutpostSettingsData& D = Settings->MutableData();
		const FName Id = Rows[RowIndex].Id;

		if (Id == TEXT("Fov")) D.FieldOfView = Val;
		else if (Id == TEXT("Brightness")) D.Brightness = Val;
		else if (Id == TEXT("MasterVolume")) D.MasterVolume = Val;
		else if (Id == TEXT("SfxVolume")) D.SfxVolume = Val;
		else if (Id == TEXT("VoicesVolume")) D.VoicesVolume = Val;
		else if (Id == TEXT("MusicVolume")) D.MusicVolume = Val;
		else if (Id == TEXT("UiVolume")) D.UiVolume = Val;
		else if (Id == TEXT("MouseSens")) D.MouseSensitivity = Val;
		else if (Id == TEXT("MouseAimSens")) D.MouseAimSensitivity = Val;
		else if (Id == TEXT("StickSens")) D.StickSensitivity = Val;
		else if (Id == TEXT("StickAimSens")) D.StickAimSensitivity = Val;
		else if (Id == TEXT("HudScale")) D.InterfaceSizePercent = Val;
		else if (Id == TEXT("CameraShake")) D.CameraShake = Val;

		Settings->ApplyAndSave(false);
	}

	void CommitRebind(EOutpostInputDevice Dev, int32 BindIndex, const FString& PrimaryKey, const FString& ModifierKey)
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		UOutpostSettings* Settings = Sub ? Sub->GetSettings() : nullptr;
		WaitingBindIndex = INDEX_NONE;
		if (!Settings)
		{
			return;
		}
		const FOutpostBindingConflict Conflict = Settings->RebindAction(Dev, BindIndex, PrimaryKey, ModifierKey);
		if (Conflict.bHadConflict)
		{
			const FText ConflictedName = OutpostMenuRules::GetLocalizedText(Conflict.ConflictingLabelKey, Conflict.ConflictingActionId);
			const FText Msg = FText::Format(
				OutpostMenuRules::GetLocalizedText(TEXT("BindConflictCleared"), TEXT("Conflict: {0} was cleared")),
				ConflictedName);
			SetStatus(Msg.ToString(), 10.f);
		}
		else
		{
			SetStatus(FString());
		}
	}

	void ResetCurrentTab()
	{
		UOutpostMenuSubsystem* Sub = OwnerPtr.Get();
		UOutpostSettings* Settings = Sub ? Sub->GetSettings() : nullptr;
		if (!Settings)
		{
			return;
		}
		WaitingBindIndex = INDEX_NONE;
		Settings->ResetTabToDefaults(ActiveSettingsTab);
		const FText TabName = GetTabTitleText(ActiveSettingsTab);
		SetStatus(FText::Format(OutpostMenuRules::GetLocalizedText(TEXT("TabWasReset"), TEXT("{0} reset to defaults")), TabName).ToString(), 6.f);
	}

	FText GetTabTitleText(EOutpostSettingsTab Tab) const
	{
		switch (Tab)
		{
		case EOutpostSettingsTab::Display:   return OutpostMenuRules::GetLocalizedText(TEXT("TabDisplay"),   TEXT("Display"));
		case EOutpostSettingsTab::Sound:     return OutpostMenuRules::GetLocalizedText(TEXT("TabSound"),     TEXT("Sound"));
		case EOutpostSettingsTab::Language:  return OutpostMenuRules::GetLocalizedText(TEXT("TabLanguage"),  TEXT("Language"));
		case EOutpostSettingsTab::Controls:  return OutpostMenuRules::GetLocalizedText(TEXT("TabControls"),  TEXT("Controls"));
		case EOutpostSettingsTab::Interface: return OutpostMenuRules::GetLocalizedText(TEXT("TabInterface"), TEXT("Interface"));
		case EOutpostSettingsTab::Comfort:   return OutpostMenuRules::GetLocalizedText(TEXT("TabComfort"),   TEXT("Comfort"));
		default: return FText::GetEmpty();
		}
	}

	void InitSparks(int32 Count)
	{
		Sparks.Reset();
		const int32 N = FMath::Clamp(Count, 0, 80);
		FRandomStream Rng(20270101);
		for (int32 i = 0; i < N; ++i)
		{
			FMenuSpark S;
			S.X = Rng.FRandRange(0.f, 1920.f);
			S.Y = Rng.FRandRange(0.f, 1080.f);
			S.SpeedY = Rng.FRandRange(18.f, 64.f);
			S.Size = Rng.FRandRange(1.5f, 4.1f);
			S.Phase = Rng.FRandRange(0.f, 6.283f);
			Sparks.Add(S);
		}
	}

	void LoadFonts()
	{
		if (!ConfigPtr)
		{
			return;
		}
		const FString DisplayPath = FPaths::ProjectContentDir() / ConfigPtr->DisplayFontFile;
		if (IFileManager::Get().FileExists(*DisplayPath))
		{
			DisplayFont = MakeShared<FStandaloneCompositeFont>(FName(TEXT("Rokkitt")), DisplayPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		const FString BodyPath = FPaths::ProjectContentDir() / ConfigPtr->BodyFontFile;
		if (IFileManager::Get().FileExists(*BodyPath))
		{
			BodyFont = MakeShared<FStandaloneCompositeFont>(FName(TEXT("LibreFranklin")), BodyPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
	}

	FSlateFontInfo MakeFont(const TSharedPtr<FStandaloneCompositeFont>& FontAsset, const FName& FaceName, float UnscaledPx, float Scale, int32 OutlinePx, bool bMono = false) const
	{
		// Keep 1280x720 legible (>= 10.5 pt minimum)
		const float PtSize = FMath::Max(10.5f, UnscaledPx * Scale * 0.75f);
		const FFontOutlineSettings Outline(FMath::Max(1, FMath::RoundToInt(OutlinePx * Scale)), FLinearColor(0.02f, 0.02f, 0.02f, 0.85f));
		FSlateFontInfo Info = FontAsset.IsValid()
			? FSlateFontInfo(FontAsset, PtSize, FaceName, Outline)
			: FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), PtSize, Outline);
		if (bMono)
		{
			Info.bForceMonospaced = true;
			Info.MonospacedWidth = 0.62f;
		}
		return Info;
	}

	void EnsureFontsForScale(float Scale, bool bStrongOutlines) const
	{
		const float Quantized = FMath::RoundToFloat(Scale * 50.f) / 50.f;
		if (FMath::IsNearlyEqual(CachedFontScale, Quantized) && bCachedStrongOutlines == bStrongOutlines)
		{
			return;
		}
		CachedFontScale = Quantized;
		bCachedStrongOutlines = bStrongOutlines;
		const int32 BaseOut = bStrongOutlines ? 3 : 1;
		const int32 BigOut = bStrongOutlines ? 4 : 2;

		FontTitleBig = MakeFont(DisplayFont, TEXT("Rokkitt"), 60.f, Quantized, BigOut);
		FontPanelHeading = MakeFont(DisplayFont, TEXT("Rokkitt"), 46.f, Quantized, BigOut);
		FontMenuItem = MakeFont(DisplayFont, TEXT("Rokkitt"), 40.f, Quantized, BigOut);
		FontMenuBack = MakeFont(DisplayFont, TEXT("Rokkitt"), 32.f, Quantized, BaseOut);
		FontSubHeading = MakeFont(DisplayFont, TEXT("Rokkitt"), 30.f, Quantized, BaseOut);
		FontKeyCap = MakeFont(DisplayFont, TEXT("Rokkitt"), 23.f, Quantized, BaseOut);
		FontBody = MakeFont(BodyFont, TEXT("LibreFranklin"), 26.f, Quantized, BaseOut);
		FontBodyMono = MakeFont(BodyFont, TEXT("LibreFranklin"), 24.f, Quantized, BaseOut, true);
		FontSmall = MakeFont(BodyFont, TEXT("LibreFranklin"), 21.f, Quantized, BaseOut);
	}

	static FColor ToVertColor(const FLinearColor& Color, float AlphaMult = 1.f)
	{
		FLinearColor C = Color;
		C.A = FMath::Clamp(Color.A * AlphaMult, 0.f, 1.f);
		return C.ToFColor(true);
	}

	void FlushCustomVerts(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FSlateResourceHandle& Handle) const
	{
		if (ScratchVerts.IsEmpty() || ScratchIndices.IsEmpty())
		{
			return;
		}
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, ScratchVerts, ScratchIndices, nullptr, 0, 0, ESlateDrawEffect::None);
	}

	void AppendRectVerts(const FSlateRenderTransform& Transform, float X, float Y, float W, float H, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		if (W <= 0.1f || H <= 0.1f || Color.A * AlphaMult <= 0.001f)
		{
			return;
		}
		const FColor C = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y + H), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y + H), FVector2f::ZeroVector, C));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendHorizontalGradient(const FSlateRenderTransform& Transform, float X0, float X1, float Height, const FLinearColor& LeftCol, const FLinearColor& RightCol) const
	{
		if (X1 <= X0 + 0.1f || Height <= 0.1f)
		{
			return;
		}
		const FColor CL = ToVertColor(LeftCol, 1.f);
		const FColor CR = ToVertColor(RightCol, 1.f);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X0, 0.f), FVector2f::ZeroVector, CL));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X1, 0.f), FVector2f::ZeroVector, CR));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X1, Height), FVector2f::ZeroVector, CR));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X0, Height), FVector2f::ZeroVector, CL));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendHorizontalGradientRect(const FSlateRenderTransform& Transform, float X, float Y, float W, float H, const FLinearColor& LeftCol, const FLinearColor& RightCol) const
	{
		if (W <= 0.1f || H <= 0.1f)
		{
			return;
		}
		const FColor CL = ToVertColor(LeftCol, 1.f);
		const FColor CR = ToVertColor(RightCol, 1.f);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y), FVector2f::ZeroVector, CL));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y), FVector2f::ZeroVector, CR));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y + H), FVector2f::ZeroVector, CR));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y + H), FVector2f::ZeroVector, CL));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendTexturedRect(const FSlateRenderTransform& Transform, float X, float Y, float W, float H, const FColor& Tint) const
	{
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y), FVector2f(0.f, 0.f), Tint));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y), FVector2f(1.f, 0.f), Tint));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y + H), FVector2f(1.f, 1.f), Tint));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y + H), FVector2f(0.f, 1.f), Tint));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendCoverTexturedRect(const FSlateRenderTransform& Transform, const FVector2f& ViewSize, const FVector2f& ImgSize, const FColor& Tint) const
	{
		const float ImgAspect = (ImgSize.Y > 1.f) ? (ImgSize.X / ImgSize.Y) : (16.f / 9.f);
		const float ViewAspect = ViewSize.X / FMath::Max(1.f, ViewSize.Y);
		float U0 = 0.f, V0 = 0.f, U1 = 1.f, V1 = 1.f;
		if (ViewAspect > ImgAspect)
		{
			const float KeepV = ImgAspect / ViewAspect;
			V0 = (1.f - KeepV) * 0.5f;
			V1 = 1.f - V0;
		}
		else if (ViewAspect < ImgAspect)
		{
			const float KeepU = ViewAspect / ImgAspect;
			U0 = (1.f - KeepU) * 0.5f;
			U1 = 1.f - U0;
		}
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(0.f, 0.f), FVector2f(U0, V0), Tint));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(ViewSize.X, 0.f), FVector2f(U1, V0), Tint));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(ViewSize.X, ViewSize.Y), FVector2f(U1, V1), Tint));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(0.f, ViewSize.Y), FVector2f(U0, V1), Tint));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendDiscVerts(const FSlateRenderTransform& Transform, FVector2f Center, float Radius, int32 Segments, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		if (Radius <= 0.2f || Segments < 3)
		{
			return;
		}
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex CenterIdx = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center, FVector2f::ZeroVector, Col));
		for (int32 i = 0; i < Segments; ++i)
		{
			const float A = (2.f * PI * i) / Segments;
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius, FVector2f::ZeroVector, Col));
		}
		for (int32 i = 0; i < Segments; ++i)
		{
			const SlateIndex Next = static_cast<SlateIndex>((i + 1) % Segments);
			ScratchIndices.Add(CenterIdx);
			ScratchIndices.Add(CenterIdx + 1 + static_cast<SlateIndex>(i));
			ScratchIndices.Add(CenterIdx + 1 + Next);
		}
	}

	void AppendDiamondVerts(const FSlateRenderTransform& Transform, FVector2f Center, float HalfSize, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(0.f, -HalfSize), FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(HalfSize, 0.f), FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(0.f, HalfSize), FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(-HalfSize, 0.f), FVector2f::ZeroVector, Col));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendTriangleVerts(const FSlateRenderTransform& Transform, FVector2f A, FVector2f B, FVector2f C, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, A, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, B, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, C, FVector2f::ZeroVector, Col));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
	}

	void AppendRectOutline(const FSlateRenderTransform& Transform, float X, float Y, float W, float H, float Thickness, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		AppendRectVerts(Transform, X, Y, W, Thickness, Color, AlphaMult);
		AppendRectVerts(Transform, X, Y + H - Thickness, W, Thickness, Color, AlphaMult);
		AppendRectVerts(Transform, X, Y + Thickness, Thickness, FMath::Max(0.f, H - 2.f * Thickness), Color, AlphaMult);
		AppendRectVerts(Transform, X + W - Thickness, Y + Thickness, Thickness, FMath::Max(0.f, H - 2.f * Thickness), Color, AlphaMult);
	}

	void AppendChamferedPlate(const FSlateRenderTransform& Transform, float X, float Y, float W, float H, float Cut, const FLinearColor& Fill, const FLinearColor& Edge, float EdgeThickness) const
	{
		const float C = FMath::Clamp(Cut, 2.f, FMath::Min(W, H) * 0.45f);
		auto AddOctagon = [&](float Ox, float Oy, float Ow, float Oh, float Oc, const FLinearColor& Col)
		{
			const FColor VC = ToVertColor(Col, 1.f);
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			const FVector2f Center(Ox + Ow * 0.5f, Oy + Oh * 0.5f);
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center, FVector2f::ZeroVector, VC));
			const FVector2f Ring[8] = {
				{ Ox + Oc, Oy }, { Ox + Ow - Oc, Oy },
				{ Ox + Ow, Oy + Oc }, { Ox + Ow, Oy + Oh - Oc },
				{ Ox + Ow - Oc, Oy + Oh }, { Ox + Oc, Oy + Oh },
				{ Ox, Oy + Oh - Oc }, { Ox, Oy + Oc }
			};
			for (int32 i = 0; i < 8; ++i)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Ring[i], FVector2f::ZeroVector, VC));
			}
			for (int32 i = 0; i < 8; ++i)
			{
				ScratchIndices.Add(Base);
				ScratchIndices.Add(Base + 1 + static_cast<SlateIndex>(i));
				ScratchIndices.Add(Base + 1 + static_cast<SlateIndex>((i + 1) % 8));
			}
		};
		AddOctagon(X, Y, W, H, C, Edge);
		AddOctagon(X + EdgeThickness, Y + EdgeThickness, W - 2.f * EdgeThickness, H - 2.f * EdgeThickness, FMath::Max(1.f, C - EdgeThickness * 0.6f), Fill);
	}

	void DrawTextAligned(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FString& Text,
		const FSlateFontInfo& Font,
		FVector2f Anchor,
		float AlignX,
		float AlignY,
		const FLinearColor& Color,
		float AlphaMult = 1.f) const
	{
		if (Text.IsEmpty() || Color.A * AlphaMult <= 0.001f)
		{
			return;
		}
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2f Size(Measure->Measure(Text, Font));
		const FVector2f TopLeft(Anchor.X - Size.X * AlignX, Anchor.Y - Size.Y * AlignY);
		FLinearColor Tint = Color;
		Tint.A *= AlphaMult;
		FSlateDrawElement::MakeText(OutDrawElements, LayerId, Geom.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), Text, Font, ESlateDrawEffect::None, Tint);
	}

	int32 PaintDogTags(
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const FOutpostMenuConfig& Cfg,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const float Sx = M.TagsRect.Width / FMath::Max(1.f, Cfg.Layout.TagsWidth);
		const float Sy = M.TagsRect.Height / FMath::Max(1.f, Cfg.Layout.TagsHeight);
		const FVector2f Origin(M.TagsRect.Left, M.TagsRect.Top);
		const float AxisRad = FMath::DegreesToRadians(Cfg.Pendulum.AxisDegrees);
		const float CosAxis = FMath::Cos(AxisRad);
		const float SinAxis = FMath::Sin(AxisRad);
		const float Sk = Cfg.Pendulum.Scale;
		const FVector2f Hole(Cfg.Pendulum.HoleX, Cfg.Pendulum.HoleY);

		const FSlateBrush* Brushes[2] = { TagIntactBrushPtr, TagSeamBrushPtr };

		for (int32 t = 0; t < 2; ++t)
		{
			const FOutpostDogTagState& TagState = Pendulum.Tags[t];
			const FVector2f Hinge = TagState.HingeLocalPos();
			const float CosB = FMath::Cos(TagState.TagAngle);
			const float SinB = FMath::Sin(TagState.TagAngle);
			const float SpinScaleX = FMath::Cos(TagState.SpinAngle * 0.9f);

			const FSlateBrush* Brush = Brushes[t];
			const FVector2f ImgSize = (Brush && Brush->GetResourceObject()) ? FVector2f(Brush->GetImageSize()) : FVector2f(520.f, 339.f);

			auto MapTagCorner = [&](float Ix, float Iy, FVector2f ShadowOffsetLocal) -> FVector2f
			{
				// Exact transform order from marken.js:
				// translate(hx, hy) -> rotate(b) -> scale(cos(d*0.9), 1) -> rotate(ACHSE) -> scale(SK) -> translate(-LOCH)
				const float Px = (Ix - Hole.X) * Sk;
				const float Py = (Iy - Hole.Y) * Sk;
				const float Ax = Px * CosAxis - Py * SinAxis;
				const float Ay = Px * SinAxis + Py * CosAxis;
				const float SpX = Ax * SpinScaleX;
				const float SpY = Ay;
				const float Rx = SpX * CosB - SpY * SinB;
				const float Ry = SpX * SinB + SpY * CosB;
				const float Lx = Hinge.X + Rx + ShadowOffsetLocal.X;
				const float Ly = Hinge.Y + Ry + ShadowOffsetLocal.Y;
				return Origin + FVector2f(Lx * Sx, Ly * Sy);
			};

			if (Brush && Brush->GetResourceObject())
			{
				const FSlateResourceHandle TagHandle = Renderer->GetResourceHandle(*Brush);
				ScratchVerts.Reset();
				ScratchIndices.Reset();

				// Soft drop shadow
				const FColor ShadowCol = FColor(0, 0, 0, 115);
				{
					const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(0.f, 0.f, FVector2f(0.f, 7.f)), FVector2f(0.f, 0.f), ShadowCol));
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(ImgSize.X, 0.f, FVector2f(0.f, 7.f)), FVector2f(1.f, 0.f), ShadowCol));
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(ImgSize.X, ImgSize.Y, FVector2f(0.f, 7.f)), FVector2f(1.f, 1.f), ShadowCol));
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(0.f, ImgSize.Y, FVector2f(0.f, 7.f)), FVector2f(0.f, 1.f), ShadowCol));
					ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
					ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
				}

				// Dog tag artwork
				{
					const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(0.f, 0.f, FVector2f::ZeroVector), FVector2f(0.f, 0.f), FColor::White));
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(ImgSize.X, 0.f, FVector2f::ZeroVector), FVector2f(1.f, 0.f), FColor::White));
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(ImgSize.X, ImgSize.Y, FVector2f::ZeroVector), FVector2f(1.f, 1.f), FColor::White));
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, MapTagCorner(0.f, ImgSize.Y, FVector2f::ZeroVector), FVector2f(0.f, 1.f), FColor::White));
					ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
					ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
				}
				FlushCustomVerts(OutDrawElements, LayerId++, TagHandle);
			}

			// Beaded brass ball chain (quadratic Bezier from anchor to hinge)
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			const float Qx = (TagState.AnchorX + Hinge.X) * 0.5f + (TagState.TagAngle - TagState.ChainAngle) * 9.f + TagState.ChainVel * 3.f;
			const float Qy = (TagState.AnchorY + Hinge.Y) * 0.5f;
			const int32 Beads = FMath::Max(4, FMath::RoundToInt(TagState.ChainLength / 6.2f));
			const FLinearColor BeadDark(0.169f, 0.125f, 0.075f, 1.f);
			const FLinearColor BeadBrass(0.788f, 0.678f, 0.471f, 1.f);
			const FLinearColor BeadSpec(1.f, 0.953f, 0.839f, 1.f);

			for (int32 i = 0; i <= Beads; ++i)
			{
				const float U = static_cast<float>(i) / static_cast<float>(Beads);
				const float V = 1.f - U;
				const float Bx = V * V * TagState.AnchorX + 2.f * V * U * Qx + U * U * Hinge.X;
				const float By = V * V * TagState.AnchorY + 2.f * V * U * Qy + U * U * Hinge.Y;
				const FVector2f Pos = Origin + FVector2f(Bx * Sx, By * Sy);
				AppendDiscVerts(Transform, Pos, 3.7f * Sx, 10, BeadDark, 1.f);
				AppendDiscVerts(Transform, Pos, 2.8f * Sx, 10, BeadBrass, 1.f);
				AppendDiscVerts(Transform, Pos + FVector2f(-0.9f * Sx, -0.9f * Sy), 1.0f * Sx, 6, BeadSpec, 1.f);
			}
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
		}
		return LayerId;
	}

	int32 PaintLeftList(
		const FGeometry& Geom,
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const FOutpostMenuConfig& Cfg,
		const UOutpostMenuSubsystem* Sub,
		const FLinearColor& Ink,
		const FLinearColor& InkBright,
		const FLinearColor& Gold,
		const FLinearColor& Dim,
		const FLinearColor& Danger,
		const FLinearColor& DangerBg,
		const FLinearColor& Border,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const float S = M.Scale;
		const TArray<FLeftMenuItem> Items = BuildLeftList(Sub);
		const bool bIsMain = (Sub->GetScreen() == EOutpostMenuScreen::MainMenu);
		const FOutpostMenuRect& ListBox = bIsMain ? M.MainListRect : M.EscapeListRect;
		const float RowH = (bIsMain && SubPage == EOutpostMenuSubPage::Settings)
			? (Cfg.Layout.SettingsItemHeight * S)
			: (Cfg.Layout.ItemHeight * S);

		CachedListHitRects.Reset();
		CachedConfirmYesRect = {};
		CachedConfirmStayRect = {};

		float CursorY = ListBox.Top;

		// Pass 1: Plates, golden focus glow, rivets and inline confirmation buttons
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		TArray<float> RowTopYs;
		RowTopYs.Reserve(Items.Num());

		for (int32 i = 0; i < Items.Num(); ++i)
		{
			if (Items[i].bIsBack)
			{
				CursorY += 14.f * S;
			}
			const FOutpostMenuRect RowRect{ ListBox.Left, CursorY, ListBox.Width, RowH };
			CachedListHitRects.Add(RowRect);
			RowTopYs.Add(CursorY);

			const bool bSelected = (i == SelectedListIndex && FocusZone != EMenuFocusZone::RightPanel);
			const bool bCurrent = Items[i].bIsCurrentTab;
			if (bSelected || bCurrent)
			{
				// Soft golden outer glow when active
				if (bSelected)
				{
					AppendChamferedPlate(Transform, RowRect.Left - 3.f * S, RowRect.Top - 1.f * S, RowRect.Width + 6.f * S, RowRect.Height + 2.f * S,
						12.f * S, FLinearColor(1.f, 0.627f, 0.196f, 0.18f), FLinearColor(1.f, 0.722f, 0.290f, 0.35f), 2.f * S);
				}
				// Forged metal plate with warm dark fill and golden edge
				const FLinearColor PlateFill(0.145f, 0.133f, 0.118f, 0.96f);
				const FLinearColor PlateEdge = bSelected ? FLinearColor(1.f, 0.722f, 0.290f, 1.f) : Border;
				AppendChamferedPlate(Transform, RowRect.Left + 2.f * S, RowRect.Top + 3.f * S, RowRect.Width - 4.f * S, RowRect.Height - 6.f * S,
					10.f * S, PlateFill, PlateEdge, bSelected ? 3.f * S : 2.f * S);

				// Two brass rivets on left and right ends of the plate (matching hauptmenue.jpg)
				const float RivetY = RowRect.Top + RowRect.Height * 0.5f;
				const FVector2f LeftRivet(RowRect.Left + 18.f * S, RivetY);
				const FVector2f RightRivet(RowRect.Right() - 18.f * S, RivetY);
				AppendDiamondVerts(Transform, LeftRivet, 6.5f * S, Shadow, 0.85f);
				AppendDiamondVerts(Transform, LeftRivet, 5.f * S, Gold, 1.f);
				AppendDiamondVerts(Transform, RightRivet, 6.5f * S, Shadow, 0.85f);
				AppendDiamondVerts(Transform, RightRivet, 5.f * S, Gold, 1.f);
			}

			CursorY += RowH;

			// Inline confirmation block directly under the clicked item (no separate modal window!)
			const bool bShowConfirmHere =
				(ConfirmKind == EMenuConfirmKind::NewGame && Items[i].ActionId == TEXT("NewGame"))
				|| (ConfirmKind == EMenuConfirmKind::Unstuck && Items[i].ActionId == TEXT("Unstuck"))
				|| (ConfirmKind == EMenuConfirmKind::MainMenu && Items[i].ActionId == TEXT("MainMenu"))
				|| (ConfirmKind == EMenuConfirmKind::QuitGame && Items[i].ActionId == TEXT("QuitGame"))
				|| (ConfirmKind == EMenuConfirmKind::QuitMain && Items[i].ActionId == TEXT("Quit"));
			if (bShowConfirmHere)
			{
				const float BtnY = CursorY + 42.f * S;
				const float BtnH = 54.f * S;
				const float YesW = 174.f * S;
				const float StayW = 132.f * S;
				const float Gap = 12.f * S;
				CachedConfirmYesRect = { ListBox.Left + 32.f * S, BtnY, YesW, BtnH };
				CachedConfirmStayRect = { CachedConfirmYesRect.Right() + Gap, BtnY, StayW, BtnH };

				const bool bYesFocused = (FocusZone == EMenuFocusZone::ConfirmInline && ConfirmChoice == 1);
				const bool bStayFocused = (FocusZone == EMenuFocusZone::ConfirmInline && ConfirmChoice == 0);
				AppendChamferedPlate(Transform, CachedConfirmYesRect.Left, CachedConfirmYesRect.Top, CachedConfirmYesRect.Width, CachedConfirmYesRect.Height,
					9.f * S, bYesFocused ? FLinearColor(0.733f, 0.227f, 0.141f, 1.f) : DangerBg, bYesFocused ? Gold : Danger, bYesFocused ? 3.f * S : 2.f * S);
				AppendChamferedPlate(Transform, CachedConfirmStayRect.Left, CachedConfirmStayRect.Top, CachedConfirmStayRect.Width, CachedConfirmStayRect.Height,
					9.f * S, bStayFocused ? FLinearColor(0.20f, 0.173f, 0.133f, 1.f) : FLinearColor(0.106f, 0.098f, 0.090f, 1.f), bStayFocused ? Gold : Border, bStayFocused ? 3.f * S : 2.f * S);

				CursorY += 114.f * S;
			}
		}

		// Optional custom 9-slice plate frame if provided in menu.json
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		// Pass 2: Left list labels & inline confirm text
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const bool bHighlighted = (i == SelectedListIndex && FocusZone != EMenuFocusZone::RightPanel) || Items[i].bIsCurrentTab;
			const float PadLeft = bHighlighted ? (60.f * S) : (32.f * S);
			const FSlateFontInfo& Font = Items[i].bIsBack ? FontMenuBack : FontMenuItem;
			const FLinearColor Col = bHighlighted ? InkBright : (Items[i].bIsBack ? Dim : Ink);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Items[i].Label, Font,
				FVector2f(ListBox.Left + PadLeft, RowTopYs[i] + RowH * 0.5f), 0.f, 0.5f, Col);

			const bool bShowConfirmHere =
				(ConfirmKind == EMenuConfirmKind::NewGame && Items[i].ActionId == TEXT("NewGame"))
				|| (ConfirmKind == EMenuConfirmKind::Unstuck && Items[i].ActionId == TEXT("Unstuck"))
				|| (ConfirmKind == EMenuConfirmKind::MainMenu && Items[i].ActionId == TEXT("MainMenu"))
				|| (ConfirmKind == EMenuConfirmKind::QuitGame && Items[i].ActionId == TEXT("QuitGame"))
				|| (ConfirmKind == EMenuConfirmKind::QuitMain && Items[i].ActionId == TEXT("Quit"));
			if (bShowConfirmHere)
			{
				FString BodyText;
				FString YesText;
				if (ConfirmKind == EMenuConfirmKind::NewGame)
				{
					BodyText = OutpostMenuRules::GetLocalizedText(TEXT("AskNewGameBody"), TEXT("Start over? Your old save stays backed up.")).ToString();
					YesText = OutpostMenuRules::GetLocalizedText(TEXT("AskNewGameConfirm"), TEXT("Start new")).ToString();
				}
				else if (ConfirmKind == EMenuConfirmKind::Unstuck)
				{
					BodyText = OutpostMenuRules::GetLocalizedText(TEXT("AskUnstuckBody"), TEXT("Moves you back to Post Relief.")).ToString();
					YesText = OutpostMenuRules::GetLocalizedText(TEXT("AskUnstuckConfirm"), TEXT("Move me")).ToString();
				}
				else if (ConfirmKind == EMenuConfirmKind::MainMenu)
				{
					BodyText = OutpostMenuRules::GetLocalizedText(TEXT("AskMainMenuBody"), TEXT("Your progress is saved.")).ToString();
					YesText = OutpostMenuRules::GetLocalizedText(TEXT("AskMainMenuConfirm"), TEXT("Leave")).ToString();
				}
				else if (ConfirmKind == EMenuConfirmKind::QuitGame)
				{
					BodyText = OutpostMenuRules::GetLocalizedText(TEXT("AskQuitGameBody"), TEXT("Your progress is saved.")).ToString();
					YesText = OutpostMenuRules::GetLocalizedText(TEXT("AskQuitConfirm"), TEXT("Quit")).ToString();
				}
				else
				{
					BodyText = OutpostMenuRules::GetLocalizedText(TEXT("AskQuitMainBody"), TEXT("Leave the game?")).ToString();
					YesText = OutpostMenuRules::GetLocalizedText(TEXT("AskQuitConfirm"), TEXT("Quit")).ToString();
				}
				const FString StayText = OutpostMenuRules::GetLocalizedText(TEXT("Stay"), TEXT("Stay")).ToString();
				DrawTextAligned(Geom, OutDrawElements, LayerId, BodyText, FontBody,
					FVector2f(ListBox.Left + 32.f * S, RowTopYs[i] + RowH + 8.f * S), 0.f, 0.f, Ink);
				DrawTextAligned(Geom, OutDrawElements, LayerId, YesText, FontBody,
					FVector2f(CachedConfirmYesRect.Left + CachedConfirmYesRect.Width * 0.5f, CachedConfirmYesRect.Top + CachedConfirmYesRect.Height * 0.5f), 0.5f, 0.5f, FLinearColor::White);
				DrawTextAligned(Geom, OutDrawElements, LayerId, StayText, FontBody,
					FVector2f(CachedConfirmStayRect.Left + CachedConfirmStayRect.Width * 0.5f, CachedConfirmStayRect.Top + CachedConfirmStayRect.Height * 0.5f), 0.5f, 0.5f, InkBright);
			}
		}

		// Inline server search panel when Play() is checking for an external server (no address or key ever shown)
		const FOutpostSessionOverlayModel SessionModel = Sub->GetSessionOverlayModel();
		if (SubPage == EOutpostMenuSubPage::None && bIsMain && SessionModel.bShowSearchingInline)
		{
			const float BoxY = CursorY + 18.f * S;
			const float BoxW = ListBox.Width;
			const float BoxH = 148.f * S;
			const float BtnW = 196.f * S;
			const float BtnH = 48.f * S;
			CachedSessionPrimaryBtnRect = { ListBox.Left + 24.f * S, BoxY + BoxH - BtnH - 16.f * S, BtnW, BtnH };
			CachedSessionSecondaryBtnRect = {};

			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendChamferedPlate(Transform, ListBox.Left + 2.f * S, BoxY, BoxW - 4.f * S, BoxH, 10.f * S,
				FLinearColor(0.075f, 0.070f, 0.065f, 0.96f), Gold, 2.f * S);

			// Animated gold search bar (static when Reduced Motion is active)
			const float BarX = ListBox.Left + 24.f * S;
			const float BarY = BoxY + 62.f * S;
			const float BarW = BoxW - 48.f * S;
			const float BarH = 8.f * S;
			AppendRectVerts(Transform, BarX, BarY, BarW, BarH, FLinearColor(0.16f, 0.145f, 0.125f, 1.f));
			const UOutpostSettings* Settings = Sub->GetSettings();
			const bool bStill = Settings && Settings->IsReducedMotionEnabled();
			const float PulsePos = bStill ? 0.25f : (0.5f + 0.5f * FMath::Sin(AnimTime * 3.2f));
			const float SegW = BarW * 0.34f;
			const float SegX = BarX + (BarW - SegW) * PulsePos;
			AppendHorizontalGradientRect(Transform, SegX, BarY, SegW, BarH, FLinearColor(0.788f, 0.314f, 0.102f, 1.f), Gold);

			AppendChamferedPlate(Transform, CachedSessionPrimaryBtnRect.Left, CachedSessionPrimaryBtnRect.Top,
				CachedSessionPrimaryBtnRect.Width, CachedSessionPrimaryBtnRect.Height, 9.f * S,
				FLinearColor(0.20f, 0.173f, 0.133f, 1.f), Gold, 2.5f * S);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

			DrawTextAligned(Geom, OutDrawElements, LayerId, SessionModel.HeadlineText, FontBody,
				FVector2f(BarX, BoxY + 14.f * S), 0.f, 0.f, InkBright);
			if (!SessionModel.DetailText.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, SessionModel.DetailText, FontSmall,
					FVector2f(BarX, BoxY + 38.f * S), 0.f, 0.f, Dim);
			}
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostMenuRules::GetLocalizedText(TEXT("SessionCancel"), TEXT("Cancel")).ToString(),
				FontBody,
				FVector2f(CachedSessionPrimaryBtnRect.Left + CachedSessionPrimaryBtnRect.Width * 0.5f,
					CachedSessionPrimaryBtnRect.Top + CachedSessionPrimaryBtnRect.Height * 0.5f),
				0.5f, 0.5f, InkBright);
			return LayerId + 1;
		}
		else if (!SessionModel.bShowConnectionOverlay)
		{
			CachedSessionPrimaryBtnRect = {};
			CachedSessionSecondaryBtnRect = {};
		}

		// Show feedback banner under list (e.g. Unstuck cooldown, connection cancelled, or hardware compatibility notice)
		if (SubPage == EOutpostMenuSubPage::None)
		{
			FString Banner = StatusMessage;
			if (Banner.IsEmpty())
			{
				if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(Sub->GetGameInstance()))
				{
					const UOutpostSettings* Settings = Sub->GetSettings();
					const bool bGerman = Settings && Settings->GetData().TextLanguage.StartsWith(TEXT("de"), ESearchCase::IgnoreCase);
					Banner = Quality->GetHardwareNoticeText(bGerman);
				}
			}
			if (!Banner.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Banner, FontSmall,
					FVector2f(ListBox.Left + 32.f * S, CursorY + 14.f * S), 0.f, 0.f, Gold);
			}
		}
		return LayerId + 1;
	}

	int32 PaintConnectionOverlay(
		const FGeometry& Geom,
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const FOutpostMenuConfig& Cfg,
		const UOutpostMenuSubsystem* Sub,
		const FLinearColor& Ink,
		const FLinearColor& InkBright,
		const FLinearColor& Gold,
		const FLinearColor& Dim,
		const FLinearColor& PanelBg,
		const FLinearColor& Border,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const float S = M.Scale;
		const FOutpostSessionOverlayModel Model = Sub->GetSessionOverlayModel();
		const float CardW = FMath::Min(760.f * S, M.Viewport.X - 64.f * S);
		const float CardH = 310.f * S;
		const FOutpostMenuRect Card{ (M.Viewport.X - CardW) * 0.5f, (M.Viewport.Y - CardH) * 0.5f, CardW, CardH };
		const float PadX = 48.f * S;
		const float InnerLeft = Card.Left + PadX;
		const float InnerW = Card.Width - 2.f * PadX;

		CachedSessionPrimaryBtnRect = {};
		CachedSessionSecondaryBtnRect = {};

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		// Soft dim over live gameplay so player stays aware of the world
		AppendRectVerts(Transform, 0.f, 0.f, M.Viewport.X, M.Viewport.Y, FLinearColor(0.024f, 0.020f, 0.020f, 0.62f));
		AppendPanelFrame(Transform, Card, S, PanelBg, Border, Gold, Shadow);

		// Reconnect countdown bar (30 s window)
		if (Model.bShowCancelButton)
		{
			const float BarY = Card.Top + 156.f * S;
			const float BarH = 14.f * S;
			AppendRectVerts(Transform, InnerLeft, BarY, InnerW, BarH, FLinearColor(0.047f, 0.043f, 0.039f, 1.f));
			AppendHorizontalGradientRect(Transform, InnerLeft + 2.f * S, BarY + 2.f * S,
				FMath::Max(0.f, (InnerW - 4.f * S) * Model.ReconnectProgress), BarH - 4.f * S,
				FLinearColor(0.788f, 0.314f, 0.102f, 1.f), Gold);
			AppendRectOutline(Transform, InnerLeft, BarY, InnerW, BarH, 2.f * S, Border);

			const float BtnW = 220.f * S;
			const float BtnH = 54.f * S;
			CachedSessionPrimaryBtnRect = { InnerLeft, Card.Bottom() - 40.f * S - BtnH, BtnW, BtnH };
			AppendChamferedPlate(Transform, CachedSessionPrimaryBtnRect.Left, CachedSessionPrimaryBtnRect.Top,
				CachedSessionPrimaryBtnRect.Width, CachedSessionPrimaryBtnRect.Height, 9.f * S,
				FLinearColor(0.20f, 0.173f, 0.133f, 1.f), Gold, 3.f * S);
		}
		else if (Model.bShowPlayOfflineButton)
		{
			const float BtnH = 56.f * S;
			const float BtnY = Card.Bottom() - 42.f * S - BtnH;
			const float PrimaryW = 300.f * S;
			const float SecondaryW = 220.f * S;
			const float Gap = 18.f * S;
			CachedSessionPrimaryBtnRect = { InnerLeft, BtnY, PrimaryW, BtnH };
			CachedSessionSecondaryBtnRect = { CachedSessionPrimaryBtnRect.Right() + Gap, BtnY, SecondaryW, BtnH };

			const bool bPrimaryFocused = (OverlayButtonChoice == 0);
			const bool bSecondaryFocused = (OverlayButtonChoice == 1);
			AppendChamferedPlate(Transform, CachedSessionPrimaryBtnRect.Left, CachedSessionPrimaryBtnRect.Top,
				CachedSessionPrimaryBtnRect.Width, CachedSessionPrimaryBtnRect.Height, 9.f * S,
				bPrimaryFocused ? FLinearColor(0.26f, 0.21f, 0.13f, 1.f) : FLinearColor(0.14f, 0.12f, 0.10f, 1.f),
				bPrimaryFocused ? Gold : Border, bPrimaryFocused ? 3.f * S : 2.f * S);
			AppendChamferedPlate(Transform, CachedSessionSecondaryBtnRect.Left, CachedSessionSecondaryBtnRect.Top,
				CachedSessionSecondaryBtnRect.Width, CachedSessionSecondaryBtnRect.Height, 9.f * S,
				bSecondaryFocused ? FLinearColor(0.20f, 0.173f, 0.133f, 1.f) : FLinearColor(0.106f, 0.098f, 0.090f, 1.f),
				bSecondaryFocused ? Gold : Border, bSecondaryFocused ? 3.f * S : 2.f * S);
		}
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		// Headline & countdown text (never displays server address or client key)
		DrawTextAligned(Geom, OutDrawElements, LayerId, Model.HeadlineText, FontSubHeading,
			FVector2f(InnerLeft, Card.Top + 44.f * S), 0.f, 0.f, InkBright);
		if (!Model.DetailText.IsEmpty())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId, Model.DetailText, FontBody,
				FVector2f(InnerLeft, Card.Top + 104.f * S), 0.f, 0.f, Gold);
		}

		if (Model.bShowCancelButton)
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostMenuRules::GetLocalizedText(TEXT("SessionCancel"), TEXT("Cancel")).ToString(),
				FontBody,
				FVector2f(CachedSessionPrimaryBtnRect.Left + CachedSessionPrimaryBtnRect.Width * 0.5f,
					CachedSessionPrimaryBtnRect.Top + CachedSessionPrimaryBtnRect.Height * 0.5f),
				0.5f, 0.5f, InkBright);
		}
		else if (Model.bShowPlayOfflineButton)
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostMenuRules::GetLocalizedText(TEXT("SessionPlayOffline"), TEXT("Continue offline")).ToString(),
				FontBody,
				FVector2f(CachedSessionPrimaryBtnRect.Left + CachedSessionPrimaryBtnRect.Width * 0.5f,
					CachedSessionPrimaryBtnRect.Top + CachedSessionPrimaryBtnRect.Height * 0.5f),
				0.5f, 0.5f, InkBright);
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostMenuRules::GetLocalizedText(TEXT("MainMenu"), TEXT("Main menu")).ToString(),
				FontBody,
				FVector2f(CachedSessionSecondaryBtnRect.Left + CachedSessionSecondaryBtnRect.Width * 0.5f,
					CachedSessionSecondaryBtnRect.Top + CachedSessionSecondaryBtnRect.Height * 0.5f),
				0.5f, 0.5f, Ink);
		}
		return LayerId + 1;
	}

	void AppendPanelFrame(const FSlateRenderTransform& Transform, const FOutpostMenuRect& Panel, float S, const FLinearColor& PanelBg, const FLinearColor& Border, const FLinearColor& Gold, const FLinearColor& Shadow) const
	{
		// Outer shadow + metallic border + inner dark slate
		AppendRectVerts(Transform, Panel.Left - 4.f * S, Panel.Top - 4.f * S, Panel.Width + 8.f * S, Panel.Height + 8.f * S, Shadow, 0.72f);
		AppendChamferedPlate(Transform, Panel.Left, Panel.Top, Panel.Width, Panel.Height, 14.f * S, PanelBg, Border, 3.f * S);
		AppendRectOutline(Transform, Panel.Left + 7.f * S, Panel.Top + 7.f * S, Panel.Width - 14.f * S, Panel.Height - 14.f * S, 1.5f * S, Gold, 0.35f);

		// Four brass corner rivets matching the painted frame reference
		const float Inset = 18.f * S;
		const FVector2f Corners[4] = {
			{ Panel.Left + Inset, Panel.Top + Inset },
			{ Panel.Right() - Inset, Panel.Top + Inset },
			{ Panel.Right() - Inset, Panel.Bottom() - Inset },
			{ Panel.Left + Inset, Panel.Bottom() - Inset },
		};
		for (const FVector2f& C : Corners)
		{
			AppendDiamondVerts(Transform, C, 6.f * S, Shadow, 0.9f);
			AppendDiamondVerts(Transform, C, 4.5f * S, Gold, 0.95f);
		}
	}

	int32 PaintSettingsPanel(
		const FGeometry& Geom,
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const FOutpostMenuConfig& Cfg,
		const UOutpostMenuSubsystem* Sub,
		const FLinearColor& Ink,
		const FLinearColor& InkBright,
		const FLinearColor& Gold,
		const FLinearColor& Dim,
		const FLinearColor& Danger,
		const FLinearColor& PanelBg,
		const FLinearColor& Border,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const UOutpostSettings* Settings = Sub->GetSettings();
		if (!Settings)
		{
			return LayerId;
		}
		const float S = M.Scale;
		const FOutpostMenuRect& Panel = M.PanelRect;
		const float PadX = Cfg.Layout.PanelPadX * S;
		const float PadTop = Cfg.Layout.PanelPadTop * S;
		const float PadBot = Cfg.Layout.PanelPadBottom * S;
		const float InnerLeft = Panel.Left + PadX;
		const float InnerW = Panel.Width - 2.f * PadX;

		// Frame & Reset button
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendPanelFrame(Transform, Panel, S, PanelBg, Border, Gold, Shadow);

		const TArray<FMenuSettingRow> Rows = BuildSettingsRows(Settings);
		const int32 RowCount = Rows.Num();
		const int32 TotalCount = GetRightPanelItemCount(Settings);
		const int32 ResetIndex = TotalCount - 1;

		const float FooterH = 54.f * S;
		const float FooterY = Panel.Bottom() - PadBot - FooterH;
		const float ResetW = 240.f * S;
		CachedResetButtonRect = { InnerLeft + InnerW - ResetW, FooterY, ResetW, FooterH };
		const bool bResetFocused = (FocusZone == EMenuFocusZone::RightPanel && FocusedPanelItem == ResetIndex);
		AppendChamferedPlate(Transform, CachedResetButtonRect.Left, CachedResetButtonRect.Top, CachedResetButtonRect.Width, CachedResetButtonRect.Height,
			9.f * S, bResetFocused ? FLinearColor(0.20f, 0.173f, 0.133f, 1.f) : FLinearColor(0.106f, 0.098f, 0.090f, 1.f),
			bResetFocused ? Gold : Border, bResetFocused ? 3.f * S : 2.f * S);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		// Panel title & Footer text
		const FText TabTitle = GetTabTitleText(ActiveSettingsTab);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TabTitle.ToString(), FontPanelHeading,
			FVector2f(InnerLeft, Panel.Top + PadTop), 0.f, 0.f, InkBright);

		const FString ResetLabel = FText::Format(
			OutpostMenuRules::GetLocalizedText(TEXT("ResetTab"), TEXT("Reset {0}")),
			FText::FromString(TabTitle.ToString().ToLower())).ToString();
		DrawTextAligned(Geom, OutDrawElements, LayerId, ResetLabel, FontBody,
			FVector2f(CachedResetButtonRect.Left + CachedResetButtonRect.Width * 0.5f, CachedResetButtonRect.Top + CachedResetButtonRect.Height * 0.5f),
			0.5f, 0.5f, InkBright);

		if (!StatusMessage.IsEmpty())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId, StatusMessage, FontSmall,
				FVector2f(InnerLeft, FooterY + FooterH * 0.5f), 0.f, 0.5f, Gold);
		}
		else if (ActiveSettingsTab == EOutpostSettingsTab::Display)
		{
			FString HwNotice;
			if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(Sub->GetGameInstance()))
			{
				const bool bGerman = Settings->GetData().TextLanguage.StartsWith(TEXT("de"), ESearchCase::IgnoreCase);
				HwNotice = Quality->GetHardwareNoticeText(bGerman);
			}
			if (!HwNotice.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, HwNotice, FontSmall,
					FVector2f(InnerLeft, FooterY + FooterH * 0.5f), 0.f, 0.5f, Gold);
			}
			else if (Sub->IsUsingGamepad())
			{
				const FString Hint = FString::Printf(TEXT("[A] %s   [B] %s"),
					*OutpostMenuRules::GetLocalizedText(TEXT("HintSelect"), TEXT("Select")).ToString(),
					*OutpostMenuRules::GetLocalizedText(TEXT("HintBack"), TEXT("Back")).ToString());
				DrawTextAligned(Geom, OutDrawElements, LayerId, Hint, FontSmall,
					FVector2f(InnerLeft, FooterY + FooterH * 0.5f), 0.f, 0.5f, Dim);
			}
		}
		else if (Sub->IsUsingGamepad())
		{
			const FString Hint = FString::Printf(TEXT("[A] %s   [B] %s"),
				*OutpostMenuRules::GetLocalizedText(TEXT("HintSelect"), TEXT("Select")).ToString(),
				*OutpostMenuRules::GetLocalizedText(TEXT("HintBack"), TEXT("Back")).ToString());
			DrawTextAligned(Geom, OutDrawElements, LayerId, Hint, FontSmall,
				FVector2f(InnerLeft, FooterY + FooterH * 0.5f), 0.f, 0.5f, Dim);
		}
		LayerId++;

		// Scrollable inner viewport
		const float ScrollTop = Panel.Top + PadTop + 66.f * S;
		const float ScrollH = FMath::Max(80.f * S, FooterY - ScrollTop - 16.f * S);
		CachedScrollViewportRect = { InnerLeft - 4.f * S, ScrollTop, InnerW + 8.f * S, ScrollH };

		CachedPanelHitRects.Reset();
		CachedChoiceLeftRects.SetNum(RowCount);
		CachedChoiceRightRects.SetNum(RowCount);
		CachedSliderTrackRects.SetNum(RowCount);
		CachedSettingRowCount = RowCount;

		OutDrawElements.PushClip(FSlateClippingZone(Geom.ToPaintGeometry(
			FVector2f(CachedScrollViewportRect.Width, CachedScrollViewportRect.Height),
			FSlateLayoutTransform(FVector2f(CachedScrollViewportRect.Left, CachedScrollViewportRect.Top)))));

		float Y = ScrollTop - PanelScrollOffset;
		const float ControlColW = FMath::Min(470.f * S, InnerW * 0.52f);
		const float ControlX = InnerLeft + InnerW - ControlColW;

		// Pass 1: Row geometry
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		TArray<float> RowTops;
		TArray<float> RowHeights;
		RowTops.Reserve(RowCount);
		RowHeights.Reserve(RowCount);

		for (int32 r = 0; r < RowCount; ++r)
		{
			const FMenuSettingRow& Row = Rows[r];
			const float H = Row.Hint.IsEmpty() ? (62.f * S) : (78.f * S);
			const FOutpostMenuRect RowRect{ InnerLeft, Y, InnerW, H };
			CachedPanelHitRects.Add(RowRect);
			RowTops.Add(Y);
			RowHeights.Add(H);
			CachedChoiceLeftRects[r] = {};
			CachedChoiceRightRects[r] = {};
			CachedSliderTrackRects[r] = {};

			const bool bFocused = (FocusZone == EMenuFocusZone::RightPanel && FocusedPanelItem == r);
			AppendRectVerts(Transform, InnerLeft, Y, InnerW, 1.f * S, FLinearColor(0.216f, 0.196f, 0.169f, 1.f));
			if (bFocused)
			{
				AppendRectVerts(Transform, InnerLeft, Y + 1.f * S, InnerW, H - 2.f * S, FLinearColor(1.f, 0.784f, 0.431f, 0.11f));
				AppendRectOutline(Transform, InnerLeft, Y + 1.f * S, InnerW, H - 2.f * S, 2.f * S, Gold, 0.85f);
			}

			const float MidY = Y + H * 0.5f;
			if (Row.Type == EMenuSettingControlType::Choice)
			{
				const float ArrowW = 54.f * S;
				CachedChoiceLeftRects[r] = { ControlX, Y + 4.f * S, ArrowW, H - 8.f * S };
				CachedChoiceRightRects[r] = { ControlX + ControlColW - ArrowW, Y + 4.f * S, ArrowW, H - 8.f * S };
				const float TriH = 10.f * S;
				const float TriW = 12.f * S;
				const float Lcx = CachedChoiceLeftRects[r].Left + ArrowW * 0.5f;
				const float Rcx = CachedChoiceRightRects[r].Left + ArrowW * 0.5f;
				AppendTriangleVerts(Transform, FVector2f(Lcx - TriW * 0.5f, MidY), FVector2f(Lcx + TriW * 0.5f, MidY - TriH), FVector2f(Lcx + TriW * 0.5f, MidY + TriH), Gold);
				AppendTriangleVerts(Transform, FVector2f(Rcx + TriW * 0.5f, MidY), FVector2f(Rcx - TriW * 0.5f, MidY - TriH), FVector2f(Rcx - TriW * 0.5f, MidY + TriH), Gold);
			}
			else if (Row.Type == EMenuSettingControlType::Toggle)
			{
				const float BoxX = ControlX + 54.f * S;
				const float BoxW = 68.f * S;
				const float BoxH = 34.f * S;
				const float BoxY = MidY - BoxH * 0.5f;
				AppendRectVerts(Transform, BoxX, BoxY, BoxW, BoxH, FLinearColor(0.047f, 0.043f, 0.039f, 1.f));
				AppendRectOutline(Transform, BoxX, BoxY, BoxW, BoxH, 2.f * S, Row.bBoolValue ? Gold : Border);
				const float KnobW = 28.f * S;
				const float KnobH = 24.f * S;
				const float KnobX = Row.bBoolValue ? (BoxX + BoxW - KnobW - 5.f * S) : (BoxX + 5.f * S);
				AppendRectVerts(Transform, KnobX, BoxY + 5.f * S, KnobW, KnobH, Row.bBoolValue ? Gold : Border);
			}
			else if (Row.Type == EMenuSettingControlType::Slider)
			{
				const float TrackX = ControlX + 54.f * S;
				const float ValColW = 86.f * S;
				const float TrackW = FMath::Max(60.f * S, ControlColW - 54.f * S - ValColW - 14.f * S);
				const float TrackH = 18.f * S;
				const float TrackY = MidY - TrackH * 0.5f;
				CachedSliderTrackRects[r] = { TrackX, Y + 4.f * S, TrackW, H - 8.f * S };

				const float Frac = FMath::Clamp(
					static_cast<float>(Row.IntValue - Row.MinValue) / FMath::Max(1.f, static_cast<float>(Row.MaxValue - Row.MinValue)),
					0.f, 1.f);
				AppendRectVerts(Transform, TrackX, TrackY, TrackW, TrackH, FLinearColor(0.047f, 0.043f, 0.039f, 1.f));
				AppendHorizontalGradientRect(Transform, TrackX + 2.f * S, TrackY + 2.f * S, FMath::Max(0.f, (TrackW - 4.f * S) * Frac), TrackH - 4.f * S,
					FLinearColor(0.788f, 0.314f, 0.102f, 1.f), FLinearColor(1.f, 0.714f, 0.251f, 1.f));
				AppendRectOutline(Transform, TrackX, TrackY, TrackW, TrackH, 2.f * S, FLinearColor(0.416f, 0.384f, 0.333f, 1.f));

				// Crisp thumb bar
				const float ThumbW = 14.f * S;
				const float ThumbH = 34.f * S;
				const float ThumbX = TrackX + TrackW * Frac - ThumbW * 0.5f;
				AppendRectVerts(Transform, ThumbX, MidY - ThumbH * 0.5f, ThumbW, ThumbH, FLinearColor(1.f, 0.941f, 0.800f, 1.f));
				AppendRectOutline(Transform, ThumbX, MidY - ThumbH * 0.5f, ThumbW, ThumbH, 2.f * S, Shadow);
			}
			Y += H;
		}

		// Controls tab: 2-column keybinding / controller binding grid
		TArray<FOutpostMenuRect> BindingRects;
		TArray<int32> DuplicateBindingIndices;
		const TArray<FOutpostActionBinding>* ActiveBindings = nullptr;
		if (ActiveSettingsTab == EOutpostSettingsTab::Controls)
		{
			Y += 12.f * S;
			const bool bPad = (Settings->GetData().ActiveDevice == EOutpostInputDevice::Controller);
			ActiveBindings = bPad ? &Settings->GetData().GamepadBindings : &Settings->GetData().KeyBindings;
			DuplicateBindingIndices = OutpostSettingsRules::FindDuplicateBindingIndices(*ActiveBindings);

			const float ColGap = 40.f * S;
			const float ColW = (InnerW - ColGap) * 0.5f;
			const float BindH = 52.f * S;

			for (int32 b = 0; b < ActiveBindings->Num(); ++b)
			{
				const int32 Col = b % 2;
				const int32 GridRow = b / 2;
				const float Bx = InnerLeft + Col * (ColW + ColGap);
				const float By = Y + GridRow * BindH;
				const FOutpostMenuRect Rect{ Bx, By, ColW, BindH };
				BindingRects.Add(Rect);
				CachedPanelHitRects.Add(Rect);

				const bool bFocused = (FocusZone == EMenuFocusZone::RightPanel && FocusedPanelItem == RowCount + b);
				const bool bWaiting = (WaitingBindIndex == b);
				const bool bEmpty = !(*ActiveBindings)[b].IsBound();
				const bool bDuplicate = DuplicateBindingIndices.Contains(b);

				AppendRectVerts(Transform, Bx, By, ColW, 1.f * S, FLinearColor(0.216f, 0.196f, 0.169f, 1.f));
				if (bFocused || bWaiting)
				{
					AppendRectVerts(Transform, Bx, By + 1.f * S, ColW, BindH - 2.f * S, FLinearColor(1.f, 0.784f, 0.431f, 0.12f));
					AppendRectOutline(Transform, Bx, By + 1.f * S, ColW, BindH - 2.f * S, 2.f * S, Gold, 0.9f);
				}

				const float CapW = bWaiting ? (168.f * S) : (136.f * S);
				const float CapH = 36.f * S;
				const float CapX = Bx + ColW - CapW - 4.f * S;
				const float CapY = By + (BindH - CapH) * 0.5f;
				const FLinearColor CapEdge = bWaiting ? Gold : ((bEmpty || bDuplicate) ? Danger : FLinearColor(0.416f, 0.384f, 0.333f, 1.f));
				AppendRectVerts(Transform, CapX, CapY, CapW, CapH, FLinearColor(0.165f, 0.149f, 0.129f, 1.f));
				AppendRectOutline(Transform, CapX, CapY, CapW, CapH, 2.f * S, CapEdge);
			}
			const int32 GridRows = (ActiveBindings->Num() + 1) / 2;
			Y += GridRows * BindH + 8.f * S;
		}

		// Language tab: 3-column language grid
		TArray<FOutpostMenuRect> LangRects;
		float LangHeaderY = Y;
		if (ActiveSettingsTab == EOutpostSettingsTab::Language)
		{
			Y += 22.f * S;
			LangHeaderY = Y;
			Y += 42.f * S;
			const float Gap = 10.f * S;
			const float TileW = (InnerW - 2.f * Gap) / 3.f;
			const float TileH = 54.f * S;

			for (int32 l = 0; l < Cfg.Languages.Num(); ++l)
			{
				const int32 Col = l % 3;
				const int32 GridRow = l / 3;
				const FOutpostMenuRect Rect{ InnerLeft + Col * (TileW + Gap), Y + GridRow * (TileH + Gap), TileW, TileH };
				LangRects.Add(Rect);
				CachedPanelHitRects.Add(Rect);

				const bool bSelectedLang = Settings->GetData().TextLanguage.Equals(Cfg.Languages[l].Code, ESearchCase::IgnoreCase);
				const bool bFocused = (FocusZone == EMenuFocusZone::RightPanel && FocusedPanelItem == RowCount + l);
				const FLinearColor Fill = bSelectedLang ? FLinearColor(0.914f, 0.827f, 0.627f, 1.f) : FLinearColor(0.090f, 0.082f, 0.075f, 1.f);
				const FLinearColor Edge = bFocused ? Gold : (bSelectedLang ? FLinearColor(1.f, 0.886f, 0.627f, 1.f) : FLinearColor(0.302f, 0.275f, 0.235f, 1.f));
				AppendRectVerts(Transform, Rect.Left, Rect.Top, Rect.Width, Rect.Height, Fill);
				AppendRectOutline(Transform, Rect.Left, Rect.Top, Rect.Width, Rect.Height, bFocused ? 3.f * S : 2.f * S, Edge);
			}
			const int32 LangRows = (Cfg.Languages.Num() + 2) / 3;
			Y += LangRows * (TileH + Gap) + 8.f * S;
		}

		// Register Reset button as final panel hit rect
		CachedPanelHitRects.Add(CachedResetButtonRect);

		const float ContentHeight = (Y + PanelScrollOffset) - ScrollTop;
		CachedMaxScroll = FMath::Max(0.f, ContentHeight - ScrollH);
		PanelScrollOffset = FMath::Clamp(PanelScrollOffset, 0.f, CachedMaxScroll);

		// Scrollbar indicator when content overflows
		if (CachedMaxScroll > 1.f)
		{
			const float BarX = InnerLeft + InnerW + 12.f * S;
			const float ThumbFrac = FMath::Clamp(ScrollH / FMath::Max(1.f, ContentHeight), 0.12f, 1.f);
			const float ThumbH = ScrollH * ThumbFrac;
			const float ScrollFrac = PanelScrollOffset / CachedMaxScroll;
			const float ThumbY = ScrollTop + (ScrollH - ThumbH) * ScrollFrac;
			AppendRectVerts(Transform, BarX, ScrollTop, 6.f * S, ScrollH, FLinearColor(0.09f, 0.082f, 0.075f, 0.9f));
			AppendRectVerts(Transform, BarX, ThumbY, 6.f * S, ThumbH, FLinearColor(0.553f, 0.498f, 0.400f, 1.f));
		}

		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		// Pass 2: Text labels inside clipped scroll viewport
		for (int32 r = 0; r < RowCount; ++r)
		{
			const FMenuSettingRow& Row = Rows[r];
			const float Ry = RowTops[r];
			const float Rh = RowHeights[r];
			const float MidY = Ry + Rh * 0.5f;

			if (Row.Hint.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Row.Label, FontBody, FVector2f(InnerLeft + 8.f * S, MidY), 0.f, 0.5f, Ink);
			}
			else
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Row.Label, FontBody, FVector2f(InnerLeft + 8.f * S, Ry + 12.f * S), 0.f, 0.f, Ink);
				DrawTextAligned(Geom, OutDrawElements, LayerId, Row.Hint, FontSmall, FVector2f(InnerLeft + 8.f * S, Ry + 44.f * S), 0.f, 0.f, Dim);
			}

			if (Row.Type == EMenuSettingControlType::Choice)
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Row.ValueText, FontBody, FVector2f(ControlX + ControlColW * 0.5f, MidY), 0.5f, 0.5f, InkBright);
			}
			else if (Row.Type == EMenuSettingControlType::Toggle)
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Row.ValueText, FontBody, FVector2f(ControlX + 138.f * S, MidY), 0.f, 0.5f, Row.bBoolValue ? InkBright : Dim);
			}
			else if (Row.Type == EMenuSettingControlType::Slider)
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Row.ValueText, FontBodyMono, FVector2f(ControlX + ControlColW - 4.f * S, MidY), 1.f, 0.5f, InkBright);
			}
		}

		if (ActiveBindings)
		{
			const bool bPad = (Settings->GetData().ActiveDevice == EOutpostInputDevice::Controller);
			const EOutpostButtonLabelStyle BtnStyle = Settings->GetData().ButtonLabels;
			for (int32 b = 0; b < ActiveBindings->Num() && b < BindingRects.Num(); ++b)
			{
				const FOutpostActionBinding& Bind = (*ActiveBindings)[b];
				const FOutpostMenuRect& Rect = BindingRects[b];
				const float MidY = Rect.Top + Rect.Height * 0.5f;
				const FString ActName = OutpostMenuRules::GetLocalizedText(Bind.LabelKey, Bind.ActionId).ToString();
				DrawTextAligned(Geom, OutDrawElements, LayerId, ActName, FontSmall, FVector2f(Rect.Left + 6.f * S, MidY), 0.f, 0.5f, Ink);

				const bool bWaiting = (WaitingBindIndex == b);
				const bool bEmpty = !Bind.IsBound();
				const bool bDuplicate = DuplicateBindingIndices.Contains(b);

				FString KeyDisplay;
				if (bWaiting)
				{
					KeyDisplay = OutpostMenuRules::GetLocalizedText(bPad ? TEXT("PressButton") : TEXT("PressKey"), bPad ? TEXT("Press a button") : TEXT("Press a key")).ToString();
				}
				else if (bEmpty)
				{
					KeyDisplay = OutpostMenuRules::GetLocalizedText(TEXT("Unbound"), TEXT("None")).ToString();
				}
				else
				{
					const FString Primary = OutpostSettingsRules::FormatKeyLabel(Bind.PrimaryKey, bPad, BtnStyle);
					if (!Bind.ModifierKey.IsEmpty())
					{
						const FString Mod = OutpostSettingsRules::FormatKeyLabel(Bind.ModifierKey, bPad, BtnStyle);
						KeyDisplay = FString::Printf(TEXT("%s + %s"), *Mod, *Primary);
					}
					else
					{
						KeyDisplay = Primary;
					}
				}
				const float CapW = bWaiting ? (168.f * S) : (136.f * S);
				const float CapCenterX = Rect.Right() - CapW * 0.5f - 4.f * S;
				const FLinearColor CapTextCol = bWaiting ? Gold : ((bEmpty || bDuplicate) ? Danger : InkBright);
				DrawTextAligned(Geom, OutDrawElements, LayerId, KeyDisplay, FontKeyCap, FVector2f(CapCenterX, MidY), 0.5f, 0.5f, CapTextCol);
			}
		}

		if (ActiveSettingsTab == EOutpostSettingsTab::Language)
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostMenuRules::GetLocalizedText(TEXT("HeaderTextAndSubs"), TEXT("Text and subtitles")).ToString(),
				FontSubHeading, FVector2f(InnerLeft, LangHeaderY), 0.f, 0.f, InkBright);
			for (int32 l = 0; l < Cfg.Languages.Num() && l < LangRects.Num(); ++l)
			{
				const bool bSelectedLang = Settings->GetData().TextLanguage.Equals(Cfg.Languages[l].Code, ESearchCase::IgnoreCase);
				const FOutpostMenuRect& Rect = LangRects[l];
				DrawTextAligned(Geom, OutDrawElements, LayerId, Cfg.Languages[l].NativeName, FontSmall,
					FVector2f(Rect.Left + 16.f * S, Rect.Top + Rect.Height * 0.5f), 0.f, 0.5f,
					bSelectedLang ? FLinearColor(0.090f, 0.078f, 0.059f, 1.f) : Ink);
			}
		}

		OutDrawElements.PopClip();
		return LayerId + 1;
	}

	int32 PaintCreditsPanel(
		const FGeometry& Geom,
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const FOutpostMenuConfig& Cfg,
		const UOutpostMenuSubsystem* Sub,
		const FLinearColor& Ink,
		const FLinearColor& InkBright,
		const FLinearColor& Gold,
		const FLinearColor& Dim,
		const FLinearColor& PanelBg,
		const FLinearColor& Border,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const float S = M.Scale;
		const FOutpostMenuRect& Panel = M.PanelRect;
		const float PadX = Cfg.Layout.PanelPadX * S;
		const float PadTop = Cfg.Layout.PanelPadTop * S;
		const float PadBot = Cfg.Layout.PanelPadBottom * S;
		const float InnerLeft = Panel.Left + PadX;
		const float InnerW = Panel.Width - 2.f * PadX;

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendPanelFrame(Transform, Panel, S, PanelBg, Border, Gold, Shadow);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		DrawTextAligned(Geom, OutDrawElements, LayerId++,
			OutpostMenuRules::GetLocalizedText(TEXT("Credits"), TEXT("Credits")).ToString(),
			FontPanelHeading, FVector2f(InnerLeft, Panel.Top + PadTop), 0.f, 0.f, InkBright);

		const float ScrollTop = Panel.Top + PadTop + 66.f * S;
		const float ScrollH = FMath::Max(120.f * S, Panel.Bottom() - PadBot - ScrollTop);
		CachedScrollViewportRect = { InnerLeft, ScrollTop, InnerW, ScrollH };

		OutDrawElements.PushClip(FSlateClippingZone(Geom.ToPaintGeometry(
			FVector2f(InnerW, ScrollH),
			FSlateLayoutTransform(FVector2f(InnerLeft, ScrollTop)))));

		float Y = ScrollTop - PanelScrollOffset;
		const float LabelColW = FMath::Min(280.f * S, InnerW * 0.30f);
		const float ValueX = InnerLeft + LabelColW + 20.f * S;
		const float ValueMaxW = FMath::Max(160.f * S, InnerW - LabelColW - 24.f * S);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

		const TArray<FOutpostCreditsSection>& Sections = Sub->GetCredits();
		if (Sections.IsEmpty())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostMenuRules::GetLocalizedText(TEXT("CreditsMissing"), TEXT("Credits file could not be loaded.")).ToString(),
				FontBody, FVector2f(InnerLeft, Y), 0.f, 0.f, Dim);
			Y += 40.f * S;
		}
		else
		{
			for (const FOutpostCreditsSection& Sec : Sections)
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Sec.Title, FontSubHeading, FVector2f(InnerLeft, Y), 0.f, 0.f, Gold);
				Y += 38.f * S;

				for (const FOutpostCreditsEntry& Entry : Sec.Entries)
				{
					// Word-wrap value text to keep credits readable at all aspect ratios.
					TArray<FString> Words;
					Entry.Value.ParseIntoArrayWS(Words);
					TArray<FString> Wrapped;
					FString CurrentLine;
					for (const FString& Word : Words)
					{
						const FString Candidate = CurrentLine.IsEmpty() ? Word : (CurrentLine + TEXT(" ") + Word);
						if (!CurrentLine.IsEmpty() && Measure->Measure(Candidate, FontSmall).X > ValueMaxW)
						{
							Wrapped.Add(CurrentLine);
							CurrentLine = Word;
						}
						else
						{
							CurrentLine = Candidate;
						}
					}
					if (!CurrentLine.IsEmpty())
					{
						Wrapped.Add(CurrentLine);
					}
					if (Wrapped.IsEmpty())
					{
						Wrapped.Add(FString());
					}

					if (!Entry.Label.IsEmpty())
					{
						// Word-wrap label column too if long
						TArray<FString> LabelWords;
						Entry.Label.ParseIntoArrayWS(LabelWords);
						TArray<FString> WrappedLabel;
						FString CurL;
						for (const FString& W : LabelWords)
						{
							const FString Cand = CurL.IsEmpty() ? W : (CurL + TEXT(" ") + W);
							if (!CurL.IsEmpty() && Measure->Measure(Cand, FontSmall).X > LabelColW)
							{
								WrappedLabel.Add(CurL);
								CurL = W;
							}
							else
							{
								CurL = Cand;
							}
						}
						if (!CurL.IsEmpty())
						{
							WrappedLabel.Add(CurL);
						}
						for (int32 li = 0; li < WrappedLabel.Num(); ++li)
						{
							DrawTextAligned(Geom, OutDrawElements, LayerId, WrappedLabel[li], FontSmall, FVector2f(InnerLeft, Y + li * 26.f * S), 0.f, 0.f, Dim);
						}
						for (int32 vi = 0; vi < Wrapped.Num(); ++vi)
						{
							DrawTextAligned(Geom, OutDrawElements, LayerId, Wrapped[vi], FontSmall, FVector2f(ValueX, Y + vi * 26.f * S), 0.f, 0.f, Ink);
						}
						const int32 LinesUsed = FMath::Max(WrappedLabel.Num(), Wrapped.Num());
						Y += LinesUsed * 26.f * S + 10.f * S;
					}
					else
					{
						for (int32 vi = 0; vi < Wrapped.Num(); ++vi)
						{
							DrawTextAligned(Geom, OutDrawElements, LayerId, Wrapped[vi], FontSmall, FVector2f(InnerLeft, Y + vi * 26.f * S), 0.f, 0.f, Ink);
						}
						Y += Wrapped.Num() * 26.f * S + 10.f * S;
					}
				}
				Y += 16.f * S;
			}
		}

		const float TotalContentH = (Y + PanelScrollOffset) - ScrollTop;
		CachedMaxScroll = FMath::Max(0.f, TotalContentH - ScrollH);
		PanelScrollOffset = FMath::Clamp(PanelScrollOffset, 0.f, CachedMaxScroll);

		OutDrawElements.PopClip();

		// Scrollbar outside clip
		if (CachedMaxScroll > 1.f)
		{
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			const float BarX = InnerLeft + InnerW + 12.f * S;
			const float ThumbFrac = FMath::Clamp(ScrollH / FMath::Max(1.f, TotalContentH), 0.12f, 1.f);
			const float ThumbH = ScrollH * ThumbFrac;
			const float ScrollFrac = PanelScrollOffset / CachedMaxScroll;
			const float ThumbY = ScrollTop + (ScrollH - ThumbH) * ScrollFrac;
			AppendRectVerts(Transform, BarX, ScrollTop, 6.f * S, ScrollH, FLinearColor(0.09f, 0.082f, 0.075f, 0.9f));
			AppendRectVerts(Transform, BarX, ThumbY, 6.f * S, ThumbH, FLinearColor(0.553f, 0.498f, 0.400f, 1.f));
			FlushCustomVerts(OutDrawElements, LayerId + 1, WhiteHandle);
			return LayerId + 2;
		}
		return LayerId + 1;
	}

	int32 PaintVideoConfirmOverlay(
		const FGeometry& Geom,
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const UOutpostSettings* Settings,
		const FLinearColor& Ink,
		const FLinearColor& InkBright,
		const FLinearColor& Gold,
		const FLinearColor& Dim,
		const FLinearColor& PanelBg,
		const FLinearColor& Border,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const float S = M.Scale;
		const float CardW = FMath::Min(680.f * S, M.Viewport.X - 64.f * S);
		const float CardH = 260.f * S;
		const float CardX = (M.Viewport.X - CardW) * 0.5f;
		const float CardY = (M.Viewport.Y - CardH) * 0.5f;

		const float BtnW = 220.f * S;
		const float BtnH = 52.f * S;
		const float BtnGap = 24.f * S;
		const float BtnRowW = BtnW * 2.f + BtnGap;
		const float BtnX = CardX + (CardW - BtnRowW) * 0.5f;
		const float BtnY = CardY + CardH - BtnH - 32.f * S;

		// Choice 0 = Revert (safe default), Choice 1 = Keep
		CachedVideoConfirmRevertRect = { BtnX, BtnY, BtnW, BtnH };
		CachedVideoConfirmKeepRect = { BtnX + BtnW + BtnGap, BtnY, BtnW, BtnH };

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(Transform, 0.f, 0.f, M.Viewport.X, M.Viewport.Y, FLinearColor(0.02f, 0.018f, 0.016f, 0.72f));
		AppendRectVerts(Transform, CardX, CardY, CardW, CardH, PanelBg);
		AppendRectOutline(Transform, CardX, CardY, CardW, CardH, 2.f * S, Gold, 0.9f);

		const float BarW = CardW - 80.f * S;
		const float BarH = 8.f * S;
		const float BarX = CardX + 40.f * S;
		const float BarY = BtnY - 30.f * S;
		const float Frac = FMath::Clamp(Settings->GetPendingVideoModeRemainingFloat() / 15.f, 0.f, 1.f);
		AppendRectVerts(Transform, BarX, BarY, BarW, BarH, FLinearColor(0.09f, 0.082f, 0.075f, 1.f));
		AppendRectVerts(Transform, BarX, BarY, BarW * Frac, BarH, Gold);

		auto PaintBtn = [&](const FOutpostMenuRect& R, bool bSel)
		{
			AppendRectVerts(Transform, R.Left, R.Top, R.Width, R.Height, bSel ? FLinearColor(0.28f, 0.22f, 0.13f, 1.f) : FLinearColor(0.11f, 0.10f, 0.09f, 1.f));
			AppendRectOutline(Transform, R.Left, R.Top, R.Width, R.Height, 2.f * S, bSel ? Gold : Border);
		};
		PaintBtn(CachedVideoConfirmRevertRect, VideoConfirmChoice == 0);
		PaintBtn(CachedVideoConfirmKeepRect, VideoConfirmChoice == 1);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		const FString Title = OutpostMenuRules::GetLocalizedText(TEXT("VideoConfirmTitle"), TEXT("Keep display settings?")).ToString();
		const FString Body = FText::Format(
			OutpostMenuRules::GetLocalizedText(TEXT("VideoConfirmBody"), TEXT("Reverting automatically in {0} s.")),
			FText::AsNumber(Settings->GetPendingVideoModeSecondsRemaining())).ToString();
		const FString RevertLabel = OutpostMenuRules::GetLocalizedText(TEXT("VideoConfirmRevert"), TEXT("Revert")).ToString();
		const FString KeepLabel = OutpostMenuRules::GetLocalizedText(TEXT("VideoConfirmKeep"), TEXT("Keep")).ToString();

		DrawTextAligned(Geom, OutDrawElements, LayerId, Title, FontSubHeading, FVector2f(CardX + CardW * 0.5f, CardY + 46.f * S), 0.5f, 0.5f, InkBright);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Body, FontBody, FVector2f(CardX + CardW * 0.5f, CardY + 104.f * S), 0.5f, 0.5f, Ink);
		DrawTextAligned(Geom, OutDrawElements, LayerId, RevertLabel, FontBody,
			FVector2f(CachedVideoConfirmRevertRect.Left + BtnW * 0.5f, BtnY + BtnH * 0.5f), 0.5f, 0.5f, VideoConfirmChoice == 0 ? Gold : Ink);
		DrawTextAligned(Geom, OutDrawElements, LayerId, KeepLabel, FontBody,
			FVector2f(CachedVideoConfirmKeepRect.Left + BtnW * 0.5f, BtnY + BtnH * 0.5f), 0.5f, 0.5f, VideoConfirmChoice == 1 ? Gold : Ink);
		return LayerId + 1;
	}

	int32 PaintFooter(
		const FGeometry& Geom,
		const FSlateRenderTransform& Transform,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostMenuLayoutMetrics& M,
		const FOutpostMenuConfig& Cfg,
		const UOutpostMenuSubsystem* Sub,
		const FLinearColor& InkBright,
		const FLinearColor& Dim,
		const FLinearColor& Border,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		if (SubPage != EOutpostMenuSubPage::None)
		{
			return LayerId;
		}
		const float S = M.Scale;
		const bool bIsMain = (Sub->GetScreen() == EOutpostMenuScreen::MainMenu);
		const float MidY = M.FooterRect.Top + M.FooterRect.Height * 0.5f;
		float X = M.FooterRect.Left;

		if (bIsMain)
		{
			const float EmblemD = Cfg.Layout.EmblemSize * S;
			const FVector2f Center(X + EmblemD * 0.5f, MidY);

			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendDiscVerts(Transform, Center, EmblemD * 0.5f + 3.f * S, 28, FLinearColor(0.231f, 0.212f, 0.184f, 1.f));
			AppendDiscVerts(Transform, Center, EmblemD * 0.5f, 28, FLinearColor(0.925f, 0.886f, 0.784f, 1.f));
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

			if (EmblemBrushPtr && EmblemBrushPtr->GetResourceObject())
			{
				const FSlateResourceHandle EmbHandle = Renderer->GetResourceHandle(*EmblemBrushPtr);
				const float InnerSz = EmblemD * 0.78f;
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendTexturedRect(Transform, Center.X - InnerSz * 0.5f, Center.Y - InnerSz * 0.5f, InnerSz, InnerSz, FColor::White);
				FlushCustomVerts(OutDrawElements, LayerId++, EmbHandle);
			}
			X += EmblemD + 16.f * S;
			DrawTextAligned(Geom, OutDrawElements, LayerId, Cfg.VersionLabel, FontSmall, FVector2f(X, MidY), 0.f, 0.5f, Dim);
			X += 130.f * S;
		}

		if (Sub->IsUsingGamepad())
		{
			const FString Hint = FString::Printf(TEXT("[A] %s   [B] %s"),
				*OutpostMenuRules::GetLocalizedText(TEXT("HintSelect"), TEXT("Select")).ToString(),
				*OutpostMenuRules::GetLocalizedText(TEXT("HintBack"), TEXT("Back")).ToString());
			DrawTextAligned(Geom, OutDrawElements, LayerId, Hint, FontSmall, FVector2f(X, MidY), 0.f, 0.5f, InkBright);
		}
		return LayerId + 1;
	}

	TWeakObjectPtr<UOutpostMenuSubsystem> OwnerPtr;
	const FOutpostMenuConfig* ConfigPtr = nullptr;
	const FSlateBrush* BgMainBrushPtr = nullptr;
	const FSlateBrush* TitleLogoBrushPtr = nullptr;
	const FSlateBrush* TagIntactBrushPtr = nullptr;
	const FSlateBrush* TagSeamBrushPtr = nullptr;
	const FSlateBrush* EmblemBrushPtr = nullptr;
	const FSlateBrush* PlateFrameBrushPtr = nullptr;
	const FSlateBrush* PanelFrameBrushPtr = nullptr;

	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;

	FOutpostDogTagPendulum Pendulum;
	TArray<FMenuSpark> Sparks;
	float AnimTime = 0.f;
	bool bWasReducedMotion = false;
	float LastPointerTagX = -1.f;

	EOutpostMenuSubPage SubPage = EOutpostMenuSubPage::None;
	EOutpostSettingsTab ActiveSettingsTab = EOutpostSettingsTab::Display;
	EMenuFocusZone FocusZone = EMenuFocusZone::LeftList;
	EMenuConfirmKind ConfirmKind = EMenuConfirmKind::None;
	int32 ConfirmChoice = 0;
	int32 VideoConfirmChoice = 0;
	int32 OverlayButtonChoice = 0;
	int32 SelectedListIndex = 0;
	int32 FocusedPanelItem = 0;
	int32 WaitingBindIndex = INDEX_NONE;
	double WaitingBindStartTime = 0.0;
	FKey HeldGamepadModifier = EKeys::Invalid;
	int32 DraggingSliderIndex = INDEX_NONE;

	float StickX = 0.f;
	float StickY = 0.f;
	float RightStickY = 0.f;
	EMenuNavDir HeldAnalogDir = EMenuNavDir::None;
	double NextAnalogRepeatTime = 0.0;

	FString StatusMessage;
	double StatusExpireTime = 0.0;

	mutable float PanelScrollOffset = 0.f;
	mutable float CachedMaxScroll = 0.f;
	mutable FOutpostMenuRect CachedScrollViewportRect;
	mutable TArray<FOutpostMenuRect> CachedListHitRects;
	mutable TArray<FOutpostMenuRect> CachedPanelHitRects;
	mutable TArray<FOutpostMenuRect> CachedChoiceLeftRects;
	mutable TArray<FOutpostMenuRect> CachedChoiceRightRects;
	mutable TArray<FOutpostMenuRect> CachedSliderTrackRects;
	mutable int32 CachedSettingRowCount = 0;
	mutable FOutpostMenuRect CachedResetButtonRect;
	mutable FOutpostMenuRect CachedConfirmYesRect;
	mutable FOutpostMenuRect CachedConfirmStayRect;
	mutable FOutpostMenuRect CachedVideoConfirmKeepRect;
	mutable FOutpostMenuRect CachedVideoConfirmRevertRect;
	mutable FOutpostMenuRect CachedSessionPrimaryBtnRect;
	mutable FOutpostMenuRect CachedSessionSecondaryBtnRect;

	mutable float CachedFontScale = -1.f;
	mutable bool bCachedStrongOutlines = false;
	mutable FSlateFontInfo FontTitleBig;
	mutable FSlateFontInfo FontPanelHeading;
	mutable FSlateFontInfo FontMenuItem;
	mutable FSlateFontInfo FontMenuBack;
	mutable FSlateFontInfo FontSubHeading;
	mutable FSlateFontInfo FontKeyCap;
	mutable FSlateFontInfo FontBody;
	mutable FSlateFontInfo FontBodyMono;
	mutable FSlateFontInfo FontSmall;

	mutable TArray<FSlateVertex> ScratchVerts;
	mutable TArray<SlateIndex> ScratchIndices;
};

// ---------------------------------------------------------------------------
// UOutpostMenuSubsystem
// ---------------------------------------------------------------------------

UOutpostMenuSubsystem* UOutpostMenuSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostMenuSubsystem>() : nullptr;
}

void UOutpostMenuSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Ensure UOutpostSettings and UOutpostSessionSubsystem initialize first.
	Collection.InitializeDependency<UOutpostSettings>();
	Collection.InitializeDependency<UOutpostSessionSubsystem>();

	const FString MenuJsonPath = FPaths::ProjectContentDir() / TEXT("Data/menu.json");
	FString LoadErr;
	if (!OutpostMenuRules::LoadConfigFromFile(MenuJsonPath, Config, &LoadErr))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost menu: %s (using built-in defaults)"), *LoadErr);
	}
	OutpostMenuRules::RegisterLocalization(Config);

	const FString CreditsPath = FPaths::ProjectContentDir() / Config.CreditsFile;
	FString CreditsErr;
	if (!OutpostMenuRules::LoadCreditsFromFile(CreditsPath, CreditsSections, &CreditsErr))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost menu: %s"), *CreditsErr);
	}

	if (UOutpostSettings* Settings = GetSettings())
	{
		TArray<FString> LangCodes;
		for (const FOutpostLanguageOption& Lang : Config.Languages)
		{
			if (!Lang.Code.IsEmpty())
			{
				LangCodes.Add(Lang.Code);
			}
		}
		Settings->ConfigureDefaults(Config.DefaultKeyBindings, Config.DefaultGamepadBindings, LangCodes);
	}

	LoadResources();

	if (FSlateApplication::IsInitialized() && !IsRunningDedicatedServer())
	{
		InputProcessor = MakeShared<FOutpostMenuInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 0);
		AppActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &UOutpostMenuSubsystem::OnApplicationActivationChanged);
	}

	PostWorldInitHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(this, &UOutpostMenuSubsystem::OnPostWorldInitialization);
	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostMenuSubsystem::OnWorldBeginTearDown);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UOutpostMenuSubsystem::OnGameModePostLogin);
	if (UOutpostSessionSubsystem* Session = GetSession())
	{
		SessionStateHandle = Session->OnStateChanged().AddUObject(this, &UOutpostMenuSubsystem::HandleSessionStateChanged);
	}
}

void UOutpostMenuSubsystem::Deinitialize()
{
	ReleaseMenuInputLock();
	if (SessionStateHandle.IsValid())
	{
		if (UOutpostSessionSubsystem* Session = GetSession())
		{
			Session->OnStateChanged().Remove(SessionStateHandle);
		}
		SessionStateHandle.Reset();
	}
	if (PostLoginHandle.IsValid())
	{
		FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
		PostLoginHandle.Reset();
	}
	if (PostWorldInitHandle.IsValid())
	{
		FWorldDelegates::OnPostWorldInitialization.Remove(PostWorldInitHandle);
		PostWorldInitHandle.Reset();
	}
	if (WorldTearDownHandle.IsValid())
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
		WorldTearDownHandle.Reset();
	}
	if (AppActivationHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(AppActivationHandle);
		AppActivationHandle.Reset();
	}
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	InputProcessor.Reset();
	RemoveWidget();
	LoadedTextures.Reset();
	Super::Deinitialize();
}

void UOutpostMenuSubsystem::LoadResources()
{
	LoadedTextures.Reset();
	if (IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		return;
	}
	auto LoadBrush = [this](const FString& RelPath, FSlateBrush& OutBrush)
	{
		OutBrush = FSlateBrush();
		if (RelPath.IsEmpty())
		{
			return;
		}
		const FString FullPath = FPaths::ProjectContentDir() / RelPath;
		if (!IFileManager::Get().FileExists(*FullPath))
		{
			return;
		}
		UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FullPath);
		if (!Tex)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost menu: failed to load texture '%s'"), *FullPath);
			return;
		}
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;
		Tex->SRGB = true;
		Tex->UpdateResource();
		LoadedTextures.Add(Tex);

		OutBrush.DrawAs = ESlateBrushDrawType::Image;
		OutBrush.Tiling = ESlateBrushTileType::NoTile;
		OutBrush.SetResourceObject(Tex);
		OutBrush.SetImageSize(FVector2f(static_cast<float>(Tex->GetSizeX()), static_cast<float>(Tex->GetSizeY())));
	};

	LoadBrush(Config.Images.MainBackground, BgMainBrush);
	LoadBrush(Config.Images.TitleLogo, TitleLogoBrush);
	LoadBrush(Config.Images.TagIntact, TagIntactBrush);
	LoadBrush(Config.Images.TagSeam, TagSeamBrush);
	LoadBrush(Config.Images.Emblem, EmblemBrush);
	LoadBrush(Config.Images.PlateFrame, PlateFrameBrush);
	LoadBrush(Config.Images.PanelFrame, PanelFrameBrush);
}

bool UOutpostMenuSubsystem::ShouldAutoOpenMainMenu(const UWorld* World) const
{
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (bForceAutoOpenMainMenuForTests)
	{
		return true;
	}
	if (GIsAutomationTesting || IsRunningCommandlet() || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	if (CVarStartInMenu.GetValueOnGameThread() == 0)
	{
		return false;
	}
	if (const IConsoleVariable* AutoVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.Autopilot")); AutoVar && AutoVar->GetInt() != 0)
	{
		return false;
	}
	return true;
}

bool UOutpostMenuSubsystem::IsSoloMainMenuSimulationHeld(const UWorld* World) const
{
	const UWorld* TargetWorld = World ? World : (GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	if (!TargetWorld || !TargetWorld->IsGameWorld())
	{
		return false;
	}
	const UOutpostSessionSubsystem* Session = GetSession();
	const EOutpostSessionState SessionState = Session ? Session->GetState() : EOutpostSessionState::Idle;
	return OutpostMenuRules::ShouldPauseSimulationInMenu(
		TargetWorld->GetNetMode(),
		CurrentScreen,
		SessionState,
		bInitialMainMenuChecked,
		ShouldAutoOpenMainMenu(TargetWorld));
}

bool UOutpostMenuSubsystem::SyncSoloMainMenuSimulationPause(UWorld* World)
{
	UWorld* TargetWorld = World ? World : (GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	if (!TargetWorld || !TargetWorld->IsGameWorld())
	{
		return false;
	}
	// Never pause multiplayer servers or clients!
	if (TargetWorld->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	const bool bShouldPause = IsSoloMainMenuSimulationHeld(TargetWorld);
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(TargetWorld) : nullptr;
	if (!PC)
	{
		PC = TargetWorld->GetFirstPlayerController();
	}
	if (!PC)
	{
		return false;
	}
	if (bShouldPause)
	{
		OnResetGameplayInput.Broadcast();
	}
	if (TargetWorld->IsPaused() != bShouldPause)
	{
		return PC->SetPause(bShouldPause);
	}
	return true;
}

void UOutpostMenuSubsystem::EnsureUnstuckComponentOnController(APlayerController* PC)
{
	if (!PC || !PC->HasAuthority())
	{
		return;
	}
	if (PC->FindComponentByClass<UOutpostUnstuckComponent>() != nullptr)
	{
		return;
	}
	UOutpostUnstuckComponent* Comp = NewObject<UOutpostUnstuckComponent>(PC, TEXT("OutpostUnstuckComponent"));
	if (Comp)
	{
		Comp->SetIsReplicated(true);
		Comp->RegisterComponent();
		PC->ForceNetUpdate();
	}
}

void UOutpostMenuSubsystem::EnsureServerUnstuckComponents(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		EnsureUnstuckComponentOnController(It->Get());
	}
}

void UOutpostMenuSubsystem::OnGameModePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!NewPlayer)
	{
		return;
	}
	if (UWorld* World = NewPlayer->GetWorld(); World && World->GetGameInstance() == GetGameInstance())
	{
		EnsureUnstuckComponentOnController(NewPlayer);
		// Immediately pause standalone world simulation at PostLogin when Main Menu will auto-open (finding #1).
		SyncSoloMainMenuSimulationPause(World);
	}
}

void UOutpostMenuSubsystem::OnApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive && MenuWidget.IsValid())
	{
		MenuWidget->ResetTransientInputState();
	}
}

void UOutpostMenuSubsystem::OnPostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS)
{
	if (!World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	bInitialMainMenuChecked = false;
	EnsureServerUnstuckComponents(World);
	SyncSoloMainMenuSimulationPause(World);
}

void UOutpostMenuSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	OnResetGameplayInput.Broadcast();
	UiFocusStack.Clear();
	ReleaseMenuInputLock();
	RemoveWidget();
	CurrentScreen = EOutpostMenuScreen::Closed;
	CurrentSubPage = EOutpostMenuSubPage::None;
	bInitialMainMenuChecked = false;
}

void UOutpostMenuSubsystem::EnsureWidgetAttached()
{
	if (MenuWidget.IsValid() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UGameViewportClient* ViewportClient = World->GetGameViewport();
	if (!ViewportClient)
	{
		return;
	}
	MenuWidget = SNew(SOutpostMenuWidget)
		.OwnerSubsystem(this)
		.Config(&Config)
		.BgMainBrush(&BgMainBrush)
		.TitleLogoBrush(&TitleLogoBrush)
		.TagIntactBrush(&TagIntactBrush)
		.TagSeamBrush(&TagSeamBrush)
		.EmblemBrush(&EmblemBrush)
		.PlateFrameBrush(&PlateFrameBrush)
		.PanelFrameBrush(&PanelFrameBrush);
	// ZOrder 50 places menus cleanly above the combat HUD & map widget (ZOrder 10).
	ViewportClient->AddViewportWidgetContent(MenuWidget.ToSharedRef(), 50);
	if (UOutpostSettings* Settings = GetSettings())
	{
		Settings->ReapplyColorVisionDeficiency();
	}
}

void UOutpostMenuSubsystem::RemoveWidget()
{
	if (!MenuWidget.IsValid())
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			if (UGameViewportClient* ViewportClient = World->GetGameViewport())
			{
				ViewportClient->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
			}
		}
	}
	MenuWidget.Reset();
}

void UOutpostMenuSubsystem::ReleaseMenuInputLock()
{
	if (!bMenuInputLockApplied)
	{
		return;
	}
	bMenuInputLockApplied = false;
	if (APlayerController* PC = LockedPlayerController.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	LockedPlayerController.Reset();
}

void UOutpostMenuSubsystem::PushUiLayer(EOutpostUiLayer Layer)
{
	UiFocusStack.Push(Layer);
	SyncTopmostUiFocus();
}

void UOutpostMenuSubsystem::PopUiLayer(EOutpostUiLayer Layer)
{
	UiFocusStack.Remove(Layer);
	SyncTopmostUiFocus();
}

void UOutpostMenuSubsystem::SyncTopmostUiFocus()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!PC && World && World->GetNetMode() == NM_Standalone)
	{
		PC = World->GetFirstPlayerController();
	}
	if (!PC)
	{
		if (UiFocusStack.IsEmpty())
		{
			ReleaseMenuInputLock();
		}
		return;
	}

	const EOutpostUiLayer Top = UiFocusStack.Top();
	if (Top == EOutpostUiLayer::None)
	{
		ReleaseMenuInputLock();
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(false);
		return;
	}

	// Resolve focus widget for the topmost open UI layer
	TSharedPtr<SWidget> TargetWidget;
	bool bLockMovement = true;
	if (Top == EOutpostUiLayer::MainOrEscapeMenu)
	{
		TargetWidget = MenuWidget;
	}
	else if (Top == EOutpostUiLayer::EndingScreen)
	{
		if (UOutpostEndingSubsystem* EndingUi = UOutpostEndingSubsystem::Get(World); EndingUi && EndingUi->IsEndingActive())
		{
			TargetWidget = EndingUi->GetFocusWidget();
		}
		else if (AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()))
		{
			TargetWidget = Hud->GetFocusWidget();
		}
	}
	else if (Top == EOutpostUiLayer::DeathScreen)
	{
		if (UOutpostDeathUiSubsystem* DeathUi = UOutpostDeathUiSubsystem::Get(World))
		{
			TargetWidget = DeathUi->GetFocusWidget();
		}
	}
	else if (Top == EOutpostUiLayer::Dialogue)
	{
		if (UOutpostConversationSubsystem* ConvUi = UOutpostConversationSubsystem::Get(World))
		{
			TargetWidget = ConvUi->GetFocusWidget();
		}
	}
	else if (Top == EOutpostUiLayer::Questbook)
	{
		if (UOutpostQuestUiSubsystem* QuestUi = UOutpostQuestUiSubsystem::Get(World))
		{
			TargetWidget = QuestUi->GetFocusWidget();
		}
	}
	else if (Top == EOutpostUiLayer::Inventory)
	{
		if (UOutpostInventoryUiSubsystem* InvUi = UOutpostInventoryUiSubsystem::Get(World))
		{
			TargetWidget = InvUi->GetFocusWidget();
		}
	}
	else if (Top == EOutpostUiLayer::DroneBench)
	{
		if (UOutpostDroneBenchSubsystem* BenchUi = UOutpostDroneBenchSubsystem::Get(World))
		{
			TargetWidget = BenchUi->GetFocusWidget();
		}
	}
	else if (Top == EOutpostUiLayer::WorldMap)
	{
		if (AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()))
		{
			TargetWidget = Hud->GetFocusWidget();
		}
	}

	// Always clear held gameplay actions/continuous fire when any overlay owns focus
	OnResetGameplayInput.Broadcast();
	if (bLockMovement)
	{
		if (!bMenuInputLockApplied || LockedPlayerController.Get() != PC)
		{
			ReleaseMenuInputLock();
			PC->FlushPressedKeys();
			PC->SetIgnoreMoveInput(true);
			PC->SetIgnoreLookInput(true);
			LockedPlayerController = PC;
			bMenuInputLockApplied = true;
		}
		FInputModeUIOnly Mode;
		if (TargetWidget.IsValid())
		{
			Mode.SetWidgetToFocus(TargetWidget);
		}
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
	else
	{
		ReleaseMenuInputLock();
		FInputModeGameAndUI Mode;
		if (TargetWidget.IsValid())
		{
			Mode.SetWidgetToFocus(TargetWidget);
		}
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}

	if (TargetWidget.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(TargetWidget, EFocusCause::SetDirectly);
	}
}

void UOutpostMenuSubsystem::ApplyInputModeForScreen()
{
	if (CurrentScreen == EOutpostMenuScreen::Closed)
	{
		PopUiLayer(EOutpostUiLayer::MainOrEscapeMenu);
	}
	else
	{
		PushUiLayer(EOutpostUiLayer::MainOrEscapeMenu);
	}
}

void UOutpostMenuSubsystem::OpenMainMenu()
{
	if (UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(GetGameInstance()))
	{
		Bench->CloseBench();
	}
	EnsureWidgetAttached();
	RefreshMainMenuSaveCache();
	if (UOutpostSettings* Settings = GetSettings())
	{
		Settings->SyncCameraShakeFromCVar();
	}
	CurrentScreen = EOutpostMenuScreen::MainMenu;
	CurrentSubPage = EOutpostMenuSubPage::None;
	if (MenuWidget.IsValid())
	{
		MenuWidget->ResetNavigationForScreen(CurrentScreen);
		MenuWidget->SetVisibility(EVisibility::Visible);
	}
	ApplyInputModeForScreen();
	SyncSoloMainMenuSimulationPause(GetTickableGameObjectWorld());
}

void UOutpostMenuSubsystem::OpenEscapeMenu()
{
	if (UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(GetGameInstance()))
	{
		Bench->CloseBench();
	}
	EnsureWidgetAttached();
	if (UOutpostSettings* Settings = GetSettings())
	{
		Settings->SyncCameraShakeFromCVar();
	}
	CurrentScreen = EOutpostMenuScreen::EscapeMenu;
	CurrentSubPage = EOutpostMenuSubPage::None;
	if (MenuWidget.IsValid())
	{
		MenuWidget->ResetNavigationForScreen(CurrentScreen);
		MenuWidget->SetVisibility(EVisibility::Visible);
	}
	ApplyInputModeForScreen();
	SyncSoloMainMenuSimulationPause(GetTickableGameObjectWorld());
}

void UOutpostMenuSubsystem::OpenConnectionOverlay()
{
	EnsureWidgetAttached();
	CurrentScreen = EOutpostMenuScreen::ConnectionOverlay;
	CurrentSubPage = EOutpostMenuSubPage::None;
	if (MenuWidget.IsValid())
	{
		MenuWidget->ResetNavigationForScreen(CurrentScreen);
		MenuWidget->SetVisibility(EVisibility::Visible);
	}
	ApplyInputModeForScreen();
	SyncSoloMainMenuSimulationPause(GetTickableGameObjectWorld());
}

void UOutpostMenuSubsystem::PlayRequested()
{
	if (UOutpostSessionSubsystem* Session = GetSession())
	{
		Session->Play();
		const EOutpostSessionState S = Session->GetState();
		if (S == EOutpostSessionState::PlayingOnline || S == EOutpostSessionState::PlayingOffline)
		{
			CloseMenu();
		}
		return;
	}
	CloseMenu();
}

void UOutpostMenuSubsystem::RefreshMainMenuSaveCache() const
{
	bMainMenuSaveCacheValid = false;
	(void)HasExistingSaveForMainMenu();
}

bool UOutpostMenuSubsystem::HasExistingSaveForMainMenu() const
{
	if (const UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		const uint64 Rev = Save->GetProfileFileRevision();
		if (!bMainMenuSaveCacheValid || CachedProfileFileRevision != Rev)
		{
			bCachedHasExistingSave = Save->HasSavedProfile(EOutpostProfileMode::Offline);
			CachedProfileFileRevision = Rev;
			bMainMenuSaveCacheValid = true;
			MainMenuSaveDiskCheckCount++;
		}
		return bCachedHasExistingSave;
	}
	return false;
}

bool UOutpostMenuSubsystem::NewGameRequested(FString* OutArchivedBackupPath)
{
	UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr;
	if (Save && !Save->ArchiveProfileForNewGame(EOutpostProfileMode::Offline, OutArchivedBackupPath))
	{
		LastStatusNotice = OutpostMenuRules::GetLocalizedText(
			TEXT("NewGameFailed"),
			TEXT("Could not back up the old save.")).ToString();
		if (MenuWidget.IsValid())
		{
			MenuWidget->SetStatus(LastStatusNotice, 6.f);
		}
		RefreshMainMenuSaveCache();
		return false;
	}
	LastStatusNotice.Empty();

	// HW1 Nachtrag P1: Activate the fresh empty Offline profile BEFORE re-initializing inventory & world state,
	// so UOutpostInventoryComponent::InitializeLoadout(..., true) keeps bPersistenceEnabled = true and binds OnBeforeSave.
	if (GetSession())
	{
		PlayOfflineRequested();
	}
	else if (Save)
	{
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
	}

	if (UWorld* World = GetTickableGameObjectWorld())
	{
		if (World->IsGameWorld() && World->GetNetMode() == NM_Standalone)
		{
			if (UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(GetGameInstance()))
			{
				Bench->CloseBench();
			}
			if (UOutpostCompanionDroneSubsystem* DroneSys = UOutpostCompanionDroneSubsystem::Find(World))
			{
				DroneSys->ResetAllCompanionsAndCooldowns();
			}
			if (UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World))
			{
				DialogSys->ResetDialogState();
			}
			for (TActorIterator<AOutpostLift> It(World); It; ++It)
			{
				It->ResetLift();
			}
			if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
			{
				QuestSys->ResetAllProgress();
			}

			APlayerController* PC = World->GetFirstPlayerController();
			AOutpostCharacter* Char = PC ? Cast<AOutpostCharacter>(PC->GetPawn()) : nullptr;
			if (!Char)
			{
				for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
				{
					Char = *It;
					break;
				}
			}
			if (Char)
			{
				Char->SetPatienceUnlocked(false);
				if (UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Char))
				{
					const FString OwnerId = Inv->GetOwnerPlayerId().IsEmpty() ? TEXT("local") : Inv->GetOwnerPlayerId();
					Inv->InitializeLoadout(OwnerId, /*bLoadFromSaveSubsystem=*/true);
				}
				const FVector StartFallback = UOutpostQuestData::ResolveLocation(World, TEXT("Deck"), FVector(-3800.f, -21200.f, 900.f));
				if (!Char->IsAlive())
				{
					Char->CompleteReviveAtLocation(StartFallback, 1.f, 0.f, false);
				}
				if (AOutpostGameMode* GM = World->GetAuthGameMode<AOutpostGameMode>(); GM && PC)
				{
					GM->TeleportPlayerToSafeSpawn(PC, 0);
				}
				else
				{
					Char->SetActorLocationAndRotation(StartFallback, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
					if (PC)
					{
						PC->SetControlRotation(FRotator::ZeroRotator);
					}
				}
			}

			// In live standalone play, reload the map cleanly after in-memory reset so every actor/crate/enemy is pristine
			// and nothing during map unload can write old progress into the fresh profile.
			if (!GIsAutomationTesting)
			{
				UGameplayStatics::OpenLevel(World, TEXT("/Engine/Maps/Entry"), true, TEXT("room=graybox"));
			}
		}
	}

	RefreshMainMenuSaveCache();
	CloseMenu();
	return true;
}

void UOutpostMenuSubsystem::PlayOfflineRequested()
{
	if (UOutpostSessionSubsystem* Session = GetSession())
	{
		Session->PlayOffline();
		return;
	}
	CloseMenu();
}

void UOutpostMenuSubsystem::CancelSessionRequested()
{
	if (UOutpostSessionSubsystem* Session = GetSession())
	{
		Session->Cancel();
	}
	OpenMainMenu();
}

void UOutpostMenuSubsystem::ReturnToMainMenuRequested()
{
	if (UOutpostSessionSubsystem* Session = GetSession())
	{
		Session->QuitToMenu();
	}
	OpenMainMenu();
}

void UOutpostMenuSubsystem::CloseMenu()
{
	if (CurrentScreen != EOutpostMenuScreen::Closed)
	{
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_back")));
	}
	CurrentScreen = EOutpostMenuScreen::Closed;
	CurrentSubPage = EOutpostMenuSubPage::None;
	if (MenuWidget.IsValid())
	{
		MenuWidget->SetVisibility(EVisibility::Collapsed);
	}
	ApplyInputModeForScreen();
	SyncSoloMainMenuSimulationPause(GetTickableGameObjectWorld());
}

void UOutpostMenuSubsystem::ToggleEscapeMenu()
{
	if (CurrentScreen == EOutpostMenuScreen::Closed)
	{
		OpenEscapeMenu();
	}
	else if (CurrentScreen == EOutpostMenuScreen::EscapeMenu)
	{
		CloseMenu();
	}
}

void UOutpostMenuSubsystem::RequestUnstuck()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!World || !PC)
	{
		return;
	}

	// Prefer replicated UOutpostUnstuckComponent when attached to PlayerController or Pawn (dedicated / remote server).
	UOutpostUnstuckComponent* Comp = PC->FindComponentByClass<UOutpostUnstuckComponent>();
	if (!Comp && PC->GetPawn())
	{
		Comp = PC->GetPawn()->FindComponentByClass<UOutpostUnstuckComponent>();
	}
	if (Comp)
	{
		if (MenuWidget.IsValid())
		{
			MenuWidget->SetStatus(OutpostMenuRules::GetLocalizedText(TEXT("UnstuckPending"), TEXT("Checking with server...")).ToString(), 5.f);
		}
		Comp->ServerRequestUnstuck();
		return;
	}

	// Direct server-authoritative path on listen server / standalone session.
	if (PC->HasAuthority())
	{
		const APawn* Pawn = PC->GetPawn();
		const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Pawn);
		const bool bAlive = Pawn != nullptr && (!Char || Char->IsAlive());
		int32 Remaining = 0;
		const double Now = World->GetTimeSeconds();
		EOutpostUnstuckDenyReason Check = OutpostMenuRules::EvaluateUnstuckRequest(bAlive, Now, LastLocalUnstuckTime, Config.UnstuckCooldownSeconds, Remaining);
		if (Check == EOutpostUnstuckDenyReason::Allowed)
		{
			Check = OutpostMenuRules::ExecuteServerUnstuckTeleport(PC, World);
			if (Check == EOutpostUnstuckDenyReason::Allowed)
			{
				LastLocalUnstuckTime = Now;
				NotifyUnstuckFeedback(true, TEXT("UnstuckSuccess"), 0);
				return;
			}
		}
		if (Check == EOutpostUnstuckDenyReason::Cooldown)
		{
			NotifyUnstuckFeedback(false, TEXT("UnstuckCooldown"), Remaining);
		}
		else if (Check == EOutpostUnstuckDenyReason::Dead)
		{
			NotifyUnstuckFeedback(false, TEXT("UnstuckDead"), 0);
		}
		else
		{
			NotifyUnstuckFeedback(false, TEXT("UnstuckNoSpot"), 0);
		}
	}
	else
	{
		NotifyUnstuckFeedback(false, TEXT("UnstuckNoSpot"), 0);
	}
}

void UOutpostMenuSubsystem::NotifyUnstuckFeedback(bool bSuccess, const FString& MessageKey, int32 RemainingSeconds)
{
	FText Msg;
	if (MessageKey == TEXT("UnstuckCooldown"))
	{
		Msg = FText::Format(
			OutpostMenuRules::GetLocalizedText(TEXT("UnstuckCooldown"), TEXT("Unstuck available in {0} s.")),
			FText::AsNumber(FMath::Max(1, RemainingSeconds)));
	}
	else
	{
		Msg = OutpostMenuRules::GetLocalizedText(MessageKey, bSuccess ? TEXT("Moved back to Post Relief.") : TEXT("Unstuck unavailable."));
	}
	if (MenuWidget.IsValid())
	{
		MenuWidget->SetStatus(Msg.ToString(), 6.f);
	}
	if (bSuccess && CurrentScreen == EOutpostMenuScreen::EscapeMenu)
	{
		CloseMenu();
	}
}

void UOutpostMenuSubsystem::QuitGameRequested()
{
	if (UOutpostSessionSubsystem* Session = GetSession())
	{
		Session->QuitGame();
		return;
	}
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (World)
	{
		UKismetSystemLibrary::QuitGame(World, PC, EQuitPreference::Quit, false);
	}
}

bool UOutpostMenuSubsystem::IsLocalPlayerInParty() const
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!World || !PC)
	{
		return false;
	}
	const FString LocalKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
	if (LocalKey.IsEmpty())
	{
		return false;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(World))
	{
		if (const FOutpostReplicatedQuestSummary* Summary = State->FindPlayerSummary(LocalKey))
		{
			return Summary->PartyId > 0;
		}
	}
	if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		return QuestSys->GetPlayerParty(LocalKey) > 0;
	}
	return false;
}

void UOutpostMenuSubsystem::LeavePartyRequested()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!World || !PC)
	{
		return;
	}
	if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
	{
		QuestCtrl->RequestLeaveParty();
	}
	else if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->LeaveParty(UOutpostQuestSubsystem::ResolvePlayerKey(PC));
	}
	CloseMenu();
}

UOutpostSettings* UOutpostMenuSubsystem::GetSettings() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UOutpostSettings>() : nullptr;
}

UOutpostSessionSubsystem* UOutpostMenuSubsystem::GetSession() const
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			return UOutpostSessionSubsystem::Find(World);
		}
		return GI->GetSubsystem<UOutpostSessionSubsystem>();
	}
	return nullptr;
}

FOutpostSessionOverlayModel UOutpostMenuSubsystem::GetSessionOverlayModel() const
{
	if (const UOutpostSessionSubsystem* Session = GetSession())
	{
		return OutpostMenuRules::BuildSessionOverlayModel(
			Session->GetState(),
			Session->GetReconnectSecondsRemaining(),
			Session->GetStatusNotice());
	}
	return FOutpostSessionOverlayModel();
}

void UOutpostMenuSubsystem::HandleSessionStateChanged(EOutpostSessionState NewState, const FText& StatusNotice)
{
	switch (NewState)
	{
	case EOutpostSessionState::PlayingOnline:
	case EOutpostSessionState::PlayingOffline:
		CloseMenu();
		break;

	case EOutpostSessionState::SearchingServer:
		if (CurrentScreen != EOutpostMenuScreen::MainMenu)
		{
			OpenMainMenu();
		}
		break;

	case EOutpostSessionState::Reconnecting:
	case EOutpostSessionState::ReconnectTimedOut:
		if (UOutpostSettings* Settings = GetSettings(); Settings && Settings->HasPendingVideoModeConfirm())
		{
			Settings->RevertPendingVideoMode();
		}
		OpenConnectionOverlay();
		break;

	case EOutpostSessionState::Idle:
		if (CurrentScreen != EOutpostMenuScreen::MainMenu)
		{
			OpenMainMenu();
		}
		else
		{
			SyncSoloMainMenuSimulationPause(GetTickableGameObjectWorld());
		}
		if (MenuWidget.IsValid() && !StatusNotice.IsEmpty())
		{
			MenuWidget->SetStatus(StatusNotice.ToString(), 6.f);
		}
		break;
	}
}

FText UOutpostMenuSubsystem::GetEscapeLocationTitle() const
{
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (const AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr)
	{
		const FOutpostHudSnapshot& Snap = Hud->GetSnapshot();
		if (!Snap.bUsingGraybox)
		{
			return OutpostMenuRules::GetLocalizedText(TEXT("LocRange"), TEXT("Shooting Range"));
		}
		if (Snap.ActiveMapLayer == EOutpostMapLayer::Hall)
		{
			return OutpostMenuRules::GetLocalizedText(TEXT("LocHall"), TEXT("Post Relief \u00B7 Hall"));
		}
		if (Snap.ActiveMapLayer == EOutpostMapLayer::Nest)
		{
			return OutpostMenuRules::GetLocalizedText(TEXT("LocNest"), TEXT("Under Relief"));
		}
	}
	return OutpostMenuRules::GetLocalizedText(TEXT("LocPostRelief"), TEXT("Post Relief"));
}

FText UOutpostMenuSubsystem::GetEscapeRegionLine() const
{
	const FString Region = OutpostMenuRules::GetLocalizedText(TEXT("LocRegion"), TEXT("The Lenience")).ToString();
	if (const UOutpostSessionSubsystem* Session = GetSession())
	{
		const FString Mode = Session->IsOnline()
			? OutpostMenuRules::GetLocalizedText(TEXT("SessionModeOnline"), TEXT("Online")).ToString()
			: OutpostMenuRules::GetLocalizedText(TEXT("SessionModeOffline"), TEXT("Offline")).ToString();
		return FText::FromString(FString::Printf(TEXT("%s \u00B7 %s"), *Region, *Mode));
	}
	return FText::FromString(Region);
}

FText UOutpostMenuSubsystem::GetEscapeQuestLine() const
{
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (const AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr)
	{
		return Hud->GetSnapshot().QuestMain;
	}
	return FText::GetEmpty();
}

void UOutpostMenuSubsystem::SetLastInputWasGamepad(bool bGamepad)
{
	if (bLastInputWasGamepad == bGamepad)
	{
		return;
	}
	bLastInputWasGamepad = bGamepad;
	if (bGamepad)
	{
		if (UOutpostSettings* Settings = GetSettings())
		{
			if (Settings->GetData().ActiveDevice != EOutpostInputDevice::Controller && (!MenuWidget.IsValid() || !MenuWidget->IsWaitingForKeyBind()))
			{
				Settings->MutableData().ActiveDevice = EOutpostInputDevice::Controller;
			}
		}
	}
}

bool UOutpostMenuSubsystem::HandlePreProcessKeyDown(const FKeyEvent& KeyEvent)
{
	const FKey Key = KeyEvent.GetKey();
	if (!IsMenuOpen())
	{
		if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
		{
			UGameInstance* GI = GetGameInstance();
			UWorld* World = GI ? GI->GetWorld() : nullptr;
			if (!World || !World->IsGameWorld())
			{
				return false;
			}
			// Let any open overlay on the unified UI stack (Ending screen, Questbook, Inventory, World Map) consume Escape first.
			// Exception: DeathScreen lets Escape open the Escape menu directly!
			if (!UiFocusStack.IsEmpty() && UiFocusStack.Top() != EOutpostUiLayer::DeathScreen)
			{
				return false;
			}
			if (APlayerController* PC = GI->GetFirstLocalPlayerController(World))
			{
				if (const AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()); Hud && Hud->IsBlockingOverlayOpen())
				{
					return false;
				}
			}
			if (const UOutpostInventoryUiSubsystem* InvUi = UOutpostInventoryUiSubsystem::Get(World); InvUi && InvUi->IsAnyWindowOpen())
			{
				return false;
			}
			if (const UOutpostQuestUiSubsystem* QuestUi = UOutpostQuestUiSubsystem::Get(World); QuestUi && QuestUi->IsQuestbookOpen())
			{
				return false;
			}
			if (const UOutpostDroneBenchSubsystem* BenchUi = UOutpostDroneBenchSubsystem::Get(World); BenchUi && BenchUi->IsBenchOpen())
			{
				return false;
			}
			SetLastInputWasGamepad(Key.IsGamepadKey());
			OpenEscapeMenu();
			return true;
		}
		return false;
	}

	if (MenuWidget.IsValid())
	{
		const bool bHandled = MenuWidget->ProcessPreKeyDown(KeyEvent);
		CurrentSubPage = MenuWidget->GetSubPage();
		return bHandled;
	}
	return false;
}

bool UOutpostMenuSubsystem::HandlePreProcessKeyUp(const FKeyEvent& KeyEvent)
{
	return (IsMenuOpen() && MenuWidget.IsValid()) ? MenuWidget->ProcessPreKeyUp(KeyEvent) : false;
}

bool UOutpostMenuSubsystem::HandlePreProcessAnalog(const FAnalogInputEvent& AnalogEvent)
{
	return (IsMenuOpen() && MenuWidget.IsValid()) ? MenuWidget->ProcessPreAnalog(AnalogEvent) : false;
}

bool UOutpostMenuSubsystem::HandlePreProcessMouseDown(const FPointerEvent& MouseEvent)
{
	return (IsMenuOpen() && MenuWidget.IsValid()) ? MenuWidget->ProcessPreMouseDown(MouseEvent) : false;
}

bool UOutpostMenuSubsystem::HandlePreProcessMouseUp(const FPointerEvent& MouseEvent)
{
	return (IsMenuOpen() && MenuWidget.IsValid()) ? MenuWidget->ProcessPreMouseUp(MouseEvent) : false;
}

bool UOutpostMenuSubsystem::HandlePreProcessMouseWheel(const FPointerEvent& WheelEvent)
{
	return (IsMenuOpen() && MenuWidget.IsValid()) ? MenuWidget->ProcessPreMouseWheel(WheelEvent) : false;
}

void UOutpostMenuSubsystem::Tick(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	if (!bInitialMainMenuChecked && GI->GetFirstLocalPlayerController(World) != nullptr && World->GetGameViewport() != nullptr)
	{
		bInitialMainMenuChecked = true;
		EnsureServerUnstuckComponents(World);

		const UOutpostSessionSubsystem* Session = GetSession();
		const EOutpostSessionState SessionState = Session ? Session->GetState() : EOutpostSessionState::Idle;
		const EOutpostMenuScreen Desired = OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(
			SessionState,
			ShouldAutoOpenMainMenu(World));
		switch (Desired)
		{
		case EOutpostMenuScreen::MainMenu:
			OpenMainMenu();
			break;
		case EOutpostMenuScreen::ConnectionOverlay:
			OpenConnectionOverlay();
			break;
		case EOutpostMenuScreen::Closed:
		default:
			CurrentScreen = EOutpostMenuScreen::Closed;
			CurrentSubPage = EOutpostMenuSubPage::None;
			if (MenuWidget.IsValid())
			{
				MenuWidget->SetVisibility(EVisibility::Collapsed);
			}
			// Explicitly apply FInputModeGameOnly after world travel so the viewport never stays stuck in UI mode.
			ApplyInputModeForScreen();
			break;
		}
		SyncSoloMainMenuSimulationPause(World);
	}
	else
	{
		SyncSoloMainMenuSimulationPause(World);
	}

	const float RealDt = (DeltaTime > KINDA_SMALL_NUMBER)
		? DeltaTime
		: (FSlateApplication::IsInitialized() ? FMath::Clamp(FSlateApplication::Get().GetDeltaTime(), 0.f, 0.1f) : (1.f / 60.f));

	if (UOutpostSettings* Settings = GetSettings())
	{
		if (Settings->TickPendingVideoModeConfirm(RealDt) && MenuWidget.IsValid())
		{
			MenuWidget->SetStatus(OutpostMenuRules::GetLocalizedText(TEXT("VideoRevertedNotice"), TEXT("Display settings were reverted.")).ToString(), 5.f);
		}
	}

	if (MenuWidget.IsValid() && IsMenuOpen())
	{
		MenuWidget->StepAnimations(RealDt);
	}
}

bool UOutpostMenuSubsystem::IsTickable() const
{
	return !IsTemplate() && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

TStatId UOutpostMenuSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostMenuSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostMenuSubsystem::GetTickableGameObjectWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}
