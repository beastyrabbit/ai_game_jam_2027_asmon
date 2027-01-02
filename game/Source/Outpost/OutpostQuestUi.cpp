#include "OutpostQuestUi.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostQuestController.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const FString QuestUiLocNamespace = TEXT("Outpost.QuestUi");

	// Canonical fallback transition coordinates matching real graybox.json markers/boxes
	// when UOutpostGrayboxData is not available (e.g. standalone rule unit tests).
	const FVector2f FallbackNordtorXYCm(-3800.f, -6200.f);        // Nordtor (vorplatz <-> raum1_eingangshalle)
	const FVector2f FallbackOsttorXYCm(2250.f, 0.f);              // sperre_osttor (raum4_innenhof <-> aussen_hof Ost)
	const FVector2f FallbackSuedtorXYCm(0.f, 2250.f);             // sperre_suedtor (raum4_innenhof <-> aussen_hof Sued)
	const FVector2f FallbackRoofAccessXYCm(1569.78f, 1569.78f);   // sperre_dach (raum4_innenhof Galerie -> aussen_dach)
	const FVector2f FallbackNestDescentXYCm(-4600.f, 0.f);        // bodenplatte_porter (raum5_porter -> nest1_schleuse)
	const FVector2f FallbackNestLiftBottomXYCm(800.f, 1800.f);    // Aufzug hinter den Eiern (nest6_hoehle)
	const FVector2f FallbackNestLiftTopXYCm(-4600.f, 2000.f);     // Ankunft beim Porter (raum5_porter)

	void BuildDefaultTransitions(TArray<FOutpostLayerTransition>& OutTransitions)
	{
		OutTransitions.Reset();
		// Outside <-> Hall (real outer/inner boundary passages from graybox.json + ebenen.json)
		OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, FallbackNordtorXYCm, FallbackNordtorXYCm, false, TEXT("Nordtor") });
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackNordtorXYCm, FallbackNordtorXYCm, false, TEXT("Nordtor") });
		OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, FallbackOsttorXYCm, FallbackOsttorXYCm, false, TEXT("sperre_osttor") });
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackOsttorXYCm, FallbackOsttorXYCm, false, TEXT("sperre_osttor") });
		OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, FallbackSuedtorXYCm, FallbackSuedtorXYCm, false, TEXT("sperre_suedtor") });
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackSuedtorXYCm, FallbackSuedtorXYCm, false, TEXT("sperre_suedtor") });
		// Hall -> Outside (Roof access via sperre_dach)
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackRoofAccessXYCm, FallbackRoofAccessXYCm, true, TEXT("sperre_dach") });
		// Hall -> Nest (descent at bodenplatte_porter)
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Nest, FallbackNestDescentXYCm, FVector2f(-5400.f, 0.f), false, TEXT("Abstieg") });
		// Nest -> Hall (exit via lift behind the eggs)
		OutTransitions.Add({ EOutpostMapLayer::Nest, EOutpostMapLayer::Hall, FallbackNestLiftBottomXYCm, FallbackNestLiftTopXYCm, false, TEXT("Aufzug") });
	}

	EOutpostMapLayer ParseMapLayerName(FName LayerName)
	{
		const FString S = LayerName.ToString();
		if (S.Equals(TEXT("hall"), ESearchCase::IgnoreCase)) { return EOutpostMapLayer::Hall; }
		if (S.Equals(TEXT("nest"), ESearchCase::IgnoreCase)) { return EOutpostMapLayer::Nest; }
		return EOutpostMapLayer::Outside;
	}

	const FOutpostRegionDef* FindRegionDef(const FOutpostQuestUiConfig& Config, FName ZoneKey)
	{
		const FString KeyStr = ZoneKey.ToString();
		for (const FOutpostRegionDef& R : Config.Regions)
		{
			if (R.ZoneKey.Equals(KeyStr, ESearchCase::IgnoreCase))
			{
				return &R;
			}
		}
		return nullptr;
	}
}

// ---------------------------------------------------------------------------
// FOutpostRegionBannerState (3 s upper-third banner, deferred while in combat)
// ---------------------------------------------------------------------------

void FOutpostRegionBannerState::NotifyRegion(FName NewZone, bool bInCombat, const FOutpostQuestUiConfig& Config, bool bGerman)
{
	if (NewZone.IsNone() || NewZone == LastAnnouncedZone)
	{
		return;
	}
	if (bInCombat)
	{
		// Defer until combat ends (welt.md / entscheidungen.md rule).
		PendingZone = NewZone;
		return;
	}
	PendingZone = NAME_None;
	LastAnnouncedZone = NewZone;
	TotalDuration = FMath::Max(0.5f, Config.RegionBannerDurationSeconds);
	RemainingSeconds = TotalDuration;

	if (const FOutpostRegionDef* Def = FindRegionDef(Config, NewZone))
	{
		ActiveTitle = (bGerman && !Def->TitleDe.IsEmpty()) ? Def->TitleDe : Def->TitleEn;
		ActiveSoldierNick = (bGerman && !Def->SoldierNickDe.IsEmpty()) ? Def->SoldierNickDe : Def->SoldierNickEn;
	}
	else
	{
		ActiveTitle = NewZone.ToString();
		ActiveSoldierNick.Empty();
	}
}

void FOutpostRegionBannerState::Tick(float DeltaSeconds, bool bInCombat, const FOutpostQuestUiConfig& Config, bool bGerman)
{
	if (RemainingSeconds > 0.f)
	{
		RemainingSeconds = FMath::Max(0.f, RemainingSeconds - FMath::Max(0.f, DeltaSeconds));
		if (RemainingSeconds <= 0.f)
		{
			ActiveTitle.Empty();
			ActiveSoldierNick.Empty();
		}
	}
	if (!bInCombat && !PendingZone.IsNone() && !IsVisible())
	{
		const FName ToShow = PendingZone;
		PendingZone = NAME_None;
		NotifyRegion(ToShow, false, Config, bGerman);
	}
}

// ---------------------------------------------------------------------------
// OutpostQuestUiRules
// ---------------------------------------------------------------------------

namespace OutpostQuestUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostQuestUiConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
			return false;
		}
		FOutpostQuestUiConfig Parsed;
		FText FailReason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, true, &FailReason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid quest_ui.json: %s"), *FailReason.ToString()); }
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void RegisterLocalization(const FOutpostQuestUiConfig& Config)
	{
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostQuestUiLocEntry& E : Config.Localization)
		{
			if (E.Key.IsEmpty() || E.En.IsEmpty()) { continue; }
			FPolyglotTextData Poly(ELocalizedTextSourceCategory::Game, QuestUiLocNamespace, E.Key, E.En, TEXT("en"));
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
		if (FText::FindTextInLiveTable_Advanced(QuestUiLocNamespace, Key, OutText))
		{
			return OutText;
		}
		return FText::FromString(FallbackEnglish);
	}

	bool IsGermanCultureActive()
	{
		const FString Name = FInternationalization::Get().GetCurrentCulture()->GetName();
		return Name.StartsWith(TEXT("de"), ESearchCase::IgnoreCase);
	}

	void BuildTransitionsFromGraybox(const UOutpostGrayboxData* Graybox, TArray<FOutpostLayerTransition>& OutTransitions)
	{
		OutTransitions.Reset();
		if (!Graybox || !Graybox->IsLoaded())
		{
			BuildDefaultTransitions(OutTransitions);
			return;
		}

		auto FindMarkerXY = [Graybox](const TCHAR* NameNeedle, FVector2f& OutXY) -> bool
		{
			for (const FOutpostGrayboxMarker& M : Graybox->Markers())
			{
				if (M.Name.Equals(NameNeedle, ESearchCase::IgnoreCase) || M.Name.Contains(NameNeedle, ESearchCase::IgnoreCase))
				{
					OutXY = FVector2f(static_cast<float>(M.Pos.X), static_cast<float>(M.Pos.Y));
					return true;
				}
			}
			return false;
		};
		auto FindBoxZoneXY = [Graybox](FName ZoneName, FVector2f& OutXY) -> bool
		{
			if (ZoneName.IsNone()) { return false; }
			for (const FOutpostGrayboxBox& B : Graybox->Boxes())
			{
				if (B.Zone == ZoneName)
				{
					OutXY = FVector2f(static_cast<float>(B.Center.X), static_cast<float>(B.Center.Y));
					return true;
				}
			}
			return false;
		};

		// 1. Outside <-> Hall doors & passages from graybox markers and OpenAfterH2 boundary gates
		//    (Nordtor connects vorplatz <-> raum1_eingangshalle; sperre_osttor & sperre_suedtor connect raum4_innenhof <-> aussen_hof).
		bool bHasHallPassage = false;
		FVector2f NordtorXY;
		if (FindMarkerXY(TEXT("Nordtor"), NordtorXY))
		{
			OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, NordtorXY, NordtorXY, false, TEXT("Nordtor") });
			OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, NordtorXY, NordtorXY, false, TEXT("Nordtor") });
			bHasHallPassage = true;
		}
		const FName HallBoundaryGates[] = { FName(TEXT("sperre_osttor")), FName(TEXT("sperre_suedtor")) };
		for (const FName GateZone : HallBoundaryGates)
		{
			FVector2f GateXY;
			if (FindBoxZoneXY(GateZone, GateXY))
			{
				OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, GateXY, GateXY, false, GateZone.ToString() });
				OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, GateXY, GateXY, false, GateZone.ToString() });
				bHasHallPassage = true;
			}
		}
		if (!bHasHallPassage)
		{
			OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, FallbackNordtorXYCm, FallbackNordtorXYCm, false, TEXT("Nordtor") });
			OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackNordtorXYCm, FallbackNordtorXYCm, false, TEXT("Nordtor") });
			OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, FallbackOsttorXYCm, FallbackOsttorXYCm, false, TEXT("sperre_osttor") });
			OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackOsttorXYCm, FallbackOsttorXYCm, false, TEXT("sperre_osttor") });
			OutTransitions.Add({ EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, FallbackSuedtorXYCm, FallbackSuedtorXYCm, false, TEXT("sperre_suedtor") });
			OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, FallbackSuedtorXYCm, FallbackSuedtorXYCm, false, TEXT("sperre_suedtor") });
		}

		// 2. Roof access (sperre_dach) for high roof targets like H9 Dach
		FVector2f RoofXY = FallbackRoofAccessXYCm;
		const FName RoofGateZone = !Graybox->Outside().RoofGate.IsNone() ? Graybox->Outside().RoofGate : FName(TEXT("sperre_dach"));
		FindBoxZoneXY(RoofGateZone, RoofXY);
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, RoofXY, RoofXY, true, RoofGateZone.ToString() });

		// 3. Hall -> Nest descent (bodenplatte_porter / nest1_schleuse -> Schleuse)
		FVector2f DescentEntryXY = FallbackNestDescentXYCm;
		if (!FindBoxZoneXY(FName(TEXT("bodenplatte_porter")), DescentEntryXY))
		{
			FindBoxZoneXY(FName(TEXT("nest1_schleuse")), DescentEntryXY);
		}
		FVector2f DescentExitXY(-5400.f, 0.f);
		FindMarkerXY(TEXT("Schleuse"), DescentExitXY);
		OutTransitions.Add({ EOutpostMapLayer::Hall, EOutpostMapLayer::Nest, DescentEntryXY, DescentExitXY, false, TEXT("Abstieg") });

		// 4. Nest -> Hall exit lift ("Aufzug hinter den Eiern" / Lift.Path[0] -> "Ankunft beim Porter" / Lift.Path.Last)
		FVector2f LiftBottomXY = FallbackNestLiftBottomXYCm;
		FVector2f LiftTopXY = FallbackNestLiftTopXYCm;
		if (!Graybox->Lift().Path.IsEmpty())
		{
			const FVector& Start = Graybox->Lift().Path[0];
			const FVector& End = Graybox->Lift().Path.Last();
			LiftBottomXY = FVector2f(static_cast<float>(Start.X), static_cast<float>(Start.Y));
			LiftTopXY = FVector2f(static_cast<float>(End.X), static_cast<float>(End.Y));
		}
		else
		{
			FindMarkerXY(TEXT("Aufzug hinter den Eiern"), LiftBottomXY);
			FindMarkerXY(TEXT("Ankunft beim Porter"), LiftTopXY);
		}
		OutTransitions.Add({ EOutpostMapLayer::Nest, EOutpostMapLayer::Hall, LiftBottomXY, LiftTopXY, false, TEXT("Aufzug") });
	}

	static bool PickBestTransition(
		const TArray<FOutpostLayerTransition>& Transitions,
		EOutpostMapLayer FromLayer,
		EOutpostMapLayer ToLayer,
		const FVector2f& PlayerXYCm,
		const FVector2f& TargetXYCm,
		bool bPreferRoof,
		FOutpostLayerTransition& OutChosen)
	{
		bool bFound = false;
		float BestScore = TNumericLimits<float>::Max();
		for (const FOutpostLayerTransition& T : Transitions)
		{
			if (T.FromLayer != FromLayer || T.ToLayer != ToLayer) { continue; }
			if (bPreferRoof && !T.bRoofTransition) { continue; }
			if (!bPreferRoof && T.bRoofTransition) { continue; }
			const float Score = FVector2f::Distance(PlayerXYCm, T.EntryXYCm) + FVector2f::Distance(T.ExitXYCm, TargetXYCm);
			if (Score < BestScore)
			{
				BestScore = Score;
				OutChosen = T;
				bFound = true;
			}
		}
		return bFound;
	}

	FOutpostResolvedMapTarget ResolveTargetForLayer(
		const FOutpostQuestTargetInfo& Target,
		EOutpostMapLayer ActiveLayer,
		const FVector2f& PlayerXYCm,
		const TArray<FOutpostLayerTransition>* OptionalTransitions)
	{
		FOutpostResolvedMapTarget Out;
		const EOutpostMapLayer TargetLayer = ParseMapLayerName(Target.MapLayer);
		const FVector2f TargetXYCm(static_cast<float>(Target.LocationCm.X), static_cast<float>(Target.LocationCm.Y));
		if (TargetLayer == ActiveLayer)
		{
			Out.DisplayXYCm = TargetXYCm;
			Out.bIsSearchCircle = (Target.Kind == EOutpostQuestTargetKind::SearchCircle && Target.SearchRadiusCm > 50.f);
			Out.DisplaySearchRadiusCm = Out.bIsSearchCircle ? Target.SearchRadiusCm : 0.f;
			Out.bOnOtherLayer = false;
			Out.DistanceMeters = FVector2f::Distance(PlayerXYCm, Out.DisplayXYCm) * 0.01f;
			return Out;
		}

		TArray<FOutpostLayerTransition> DefaultList;
		const TArray<FOutpostLayerTransition>& Transitions = (OptionalTransitions && !OptionalTransitions->IsEmpty())
			? *OptionalTransitions
			: (BuildDefaultTransitions(DefaultList), DefaultList);

		const bool bHighRoofTarget = (TargetLayer == EOutpostMapLayer::Outside && Target.LocationCm.Z >= 1200.0);
		FOutpostLayerTransition Chosen;
		bool bResolved = false;

		// 1. High roof target from Hall -> roof gate (sperre_dach)
		if (ActiveLayer == EOutpostMapLayer::Hall && bHighRoofTarget)
		{
			bResolved = PickBestTransition(Transitions, EOutpostMapLayer::Hall, EOutpostMapLayer::Outside, PlayerXYCm, TargetXYCm, true, Chosen);
		}
		// 2. Direct transition matching (ActiveLayer -> TargetLayer) by direction & shortest total route
		if (!bResolved)
		{
			bResolved = PickBestTransition(Transitions, ActiveLayer, TargetLayer, PlayerXYCm, TargetXYCm, false, Chosen);
		}
		// 3. Two-hop route via Hall:
		//    - Nest -> Outside exits Nest via the lift (Nest -> Hall)
		//    - Outside -> Nest enters Hall via the nearest door toward the Nest descent (Hall -> Nest)
		if (!bResolved && ActiveLayer == EOutpostMapLayer::Nest && TargetLayer == EOutpostMapLayer::Outside)
		{
			bResolved = PickBestTransition(Transitions, EOutpostMapLayer::Nest, EOutpostMapLayer::Hall, PlayerXYCm, TargetXYCm, false, Chosen);
		}
		if (!bResolved && ActiveLayer == EOutpostMapLayer::Outside && TargetLayer == EOutpostMapLayer::Nest)
		{
			FOutpostLayerTransition Descent;
			const FVector2f DescentGoal = PickBestTransition(Transitions, EOutpostMapLayer::Hall, EOutpostMapLayer::Nest, PlayerXYCm, TargetXYCm, false, Descent)
				? Descent.EntryXYCm
				: FallbackNestDescentXYCm;
			bResolved = PickBestTransition(Transitions, EOutpostMapLayer::Outside, EOutpostMapLayer::Hall, PlayerXYCm, DescentGoal, false, Chosen);
		}

		Out.DisplayXYCm = bResolved ? Chosen.EntryXYCm : FallbackNordtorXYCm;
		Out.bIsSearchCircle = false;
		Out.DisplaySearchRadiusCm = 0.f;
		Out.bOnOtherLayer = true;
		Out.DistanceMeters = FVector2f::Distance(PlayerXYCm, Out.DisplayXYCm) * 0.01f;
		return Out;
	}

	FName ResolveRegionZoneKey(EOutpostMapLayer ActiveLayer, const FVector2f& PlayerXYCm)
	{
		if (ActiveLayer == EOutpostMapLayer::Hall) { return FName(TEXT("Hall")); }
		if (ActiveLayer == EOutpostMapLayer::Nest) { return FName(TEXT("Nest")); }
		// Outside: Soft Landing lies north around Y < -13000 cm; Post Relief courtyard surrounds origin.
		if (PlayerXYCm.Y < -13000.f) { return FName(TEXT("SoftLanding")); }
		return FName(TEXT("PostRelief"));
	}

	FString FormatPlaytime(double Seconds)
	{
		const int64 TotalSec = FMath::Max<int64>(0, FMath::FloorToInt64(Seconds));
		const int64 Hours = TotalSec / 3600;
		const int64 Mins = (TotalSec % 3600) / 60;
		const int64 Secs = TotalSec % 60;
		if (Hours > 0)
		{
			return FString::Printf(TEXT("%lld:%02lld:%02lld"), Hours, Mins, Secs);
		}
		return FString::Printf(TEXT("%02lld:%02lld"), Mins, Secs);
	}

	FOutpostQuestBookEntry MakeClientFallbackEntry(const FOutpostTrackedQuestRef& Tracked)
	{
		FOutpostQuestBookEntry E;
		E.EntryId = Tracked.EntryId;
		E.Category = Tracked.bIsMain ? FName(TEXT("main")) : FName(TEXT("side"));
		E.State = EOutpostQuestBookState::Active;
		E.TrackSlot = Tracked.TrackSlot;
		E.TitleEn = Tracked.TitleEn;
		E.TitleDe = Tracked.TitleDe;
		if (!Tracked.ActiveStepEn.IsEmpty() || !Tracked.ActiveStepDe.IsEmpty())
		{
			FOutpostQuestBookStep Step;
			Step.LabelEn = Tracked.ActiveStepEn;
			Step.LabelDe = Tracked.ActiveStepDe;
			Step.bActionable = true;
			Step.ProgressCurrent = Tracked.ProgressCurrent;
			Step.ProgressRequired = Tracked.ProgressRequired;
			if (Tracked.bHasTarget) { Step.Targets.Add(Tracked.PrimaryTarget); }
			E.Steps.Add(MoveTemp(Step));
		}
		return E;
	}

	void PartitionEntriesByCategory(
		const TArray<FOutpostQuestBookEntry>& AllEntries,
		TArray<FOutpostQuestBookEntry>& OutMainEntries,
		TArray<FOutpostQuestBookEntry>& OutSideEntries)
	{
		OutMainEntries.Reset();
		OutSideEntries.Reset();
		for (const FOutpostQuestBookEntry& E : AllEntries)
		{
			if (E.Category.IsNone() || E.Category.ToString().Equals(TEXT("main"), ESearchCase::IgnoreCase))
			{
				OutMainEntries.Add(E);
			}
			else
			{
				OutSideEntries.Add(E);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// FOutpostQuestUiInputProcessor
// ---------------------------------------------------------------------------

class FOutpostQuestUiInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostQuestUiInputProcessor(UOutpostQuestUiSubsystem* InOwner)
		: Owner(InOwner)
	{
	}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreKeyDown(InKeyEvent) : false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& InAnalogEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreAnalog(InAnalogEvent) : false;
	}

	virtual const TCHAR* GetDebugName() const override
	{
		return TEXT("OutpostQuestUiInputProcessor");
	}

private:
	TWeakObjectPtr<UOutpostQuestUiSubsystem> Owner;
};

// ---------------------------------------------------------------------------
// SOutpostQuestUiWidget (Questbook window, Region Name banner & Campaign End screen)
// ---------------------------------------------------------------------------

class SOutpostQuestUiWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostQuestUiWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UOutpostQuestUiSubsystem>, OwnerSubsystem)
		SLATE_ARGUMENT(const FOutpostQuestUiConfig*, Config)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPtr = InArgs._OwnerSubsystem;
		ConfigPtr = InArgs._Config;
		SetVisibility(EVisibility::SelfHitTestInvisible);
		LoadFonts();
		ScratchVerts.Reserve(2048);
		ScratchIndices.Reserve(4096);
	}

	bool IsQuestbookOpen() const { return bQuestbookOpen; }

	void OpenQuestbook(FName OptionalSelectEntryId = NAME_None)
	{
		bQuestbookOpen = true;
		if (!OptionalSelectEntryId.IsNone())
		{
			SelectedEntryId = OptionalSelectEntryId;
		}
		InitWindowRectIfNeeded();
		SetVisibility(EVisibility::Visible);
	}

	void CloseQuestbook()
	{
		bQuestbookOpen = false;
		bDraggingWindow = false;
		UpdateWidgetHitTestVisibility();
	}

	void ResetTransientState()
	{
		bDraggingWindow = false;
		PadLeftY = 0.f;
		HeldPadDir = 0;
		NextPadRepeatTime = 0.0;
	}

	void StepTick(float)
	{
		if (HeldPadDir != 0 && bQuestbookOpen)
		{
			const double Now = FPlatformTime::Seconds();
			if (Now >= NextPadRepeatTime)
			{
				NextPadRepeatTime = Now + 0.14;
				NavigateList(HeldPadDir);
			}
		}
	}

	bool ProcessPreKeyDown(const FKeyEvent& KeyEvent)
	{
		UOutpostQuestUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub) { return false; }

		const FKey Key = KeyEvent.GetKey();
		const FKey VirtualAcceptKey = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
		const bool bIsAccept = (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == VirtualAcceptKey || Key == EKeys::Gamepad_FaceButton_Bottom);
		Sub->SetLastInputWasGamepad(Key.IsGamepadKey());

		// Only accept Questbook hotkeys/input when Questbook is permitted on the unified UI focus stack
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Sub); Menu && !Menu->CanUiLayerReceiveInput(EOutpostUiLayer::Questbook))
		{
			return false;
		}

		// Keyboard toggle for Questbook (L or rebound Quests key).
		// Controller uses View-hold via UOutpostInputRouter ("Quests" hold rule) so View-tap still opens Map.
		if (!Key.IsGamepadKey())
		{
			const UOutpostSettings* Settings = UOutpostSettings::Get(Sub);
			const FKey BoundQuestsKey = Settings
				? Settings->GetPrimaryKeyForAction(EOutpostInputDevice::KeyboardMouse, TEXT("Quests"))
				: EKeys::L;
			const FKey EffectiveKey = BoundQuestsKey.IsValid() ? BoundQuestsKey : EKeys::L;
			if (Key == EffectiveKey)
			{
				Sub->ToggleQuestbook();
				return true;
			}
		}

		if (!bQuestbookOpen) { return false; }

		if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Left)
		{
			Sub->CloseQuestbook();
			return true;
		}
		if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up) { NavigateList(-1); return true; }
		if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down) { NavigateList(1); return true; }
		if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Tab)
		{
			bShowCompletedTab = !bShowCompletedTab;
			SelectedEntryId = NAME_None;
			return true;
		}
		if (bIsAccept)
		{
			ActivateTrackForSelected();
			return true;
		}
		if (Key == EKeys::Gamepad_FaceButton_Left)
		{
			ShowSelectedOnMap();
			return true;
		}
		return true;
	}

	bool ProcessPreAnalog(const FAnalogInputEvent& AnalogEvent)
	{
		if (!bQuestbookOpen) { return false; }
		const FKey Key = AnalogEvent.GetKey();
		const float Val = AnalogEvent.GetAnalogValue();
		if (Key == EKeys::Gamepad_LeftY || Key == EKeys::Gamepad_RightY)
		{
			PadLeftY = Val;
			const int32 Dir = (PadLeftY > 0.55f) ? -1 : (PadLeftY < -0.55f ? 1 : 0);
			if (Dir != HeldPadDir)
			{
				HeldPadDir = Dir;
				if (Dir != 0)
				{
					NextPadRepeatTime = FPlatformTime::Seconds() + 0.34;
					NavigateList(Dir);
				}
			}
			return true;
		}
		return true;
	}

	virtual bool SupportsKeyboardFocus() const override { return bQuestbookOpen; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!bDraggingWindow || !bQuestbookOpen) { return FReply::Unhandled(); }
		const FVector2f ViewSize(MyGeometry.GetLocalSize());
		LastViewportSize = ViewSize;
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		WindowRect.Left = FMath::Clamp(Pos.X - DragOffset.X, 8.f, FMath::Max(8.f, ViewSize.X - WindowRect.Width - 8.f));
		WindowRect.Top = FMath::Clamp(Pos.Y - DragOffset.Y, 8.f, FMath::Max(8.f, ViewSize.Y - WindowRect.Height - 8.f));
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostQuestUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !bQuestbookOpen || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton) { return FReply::Unhandled(); }
		const FVector2f ViewSize(MyGeometry.GetLocalSize());
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));

		if (CachedCloseRect.Contains(Pos)) { Sub->CloseQuestbook(); return FReply::Handled(); }
		if (CachedHeaderRect.Contains(Pos))
		{
			bDraggingWindow = true;
			DragOffset = Pos - FVector2f(WindowRect.Left, WindowRect.Top);
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}
		if (CachedActiveTabRect.Contains(Pos)) { bShowCompletedTab = false; SelectedEntryId = NAME_None; return FReply::Handled(); }
		if (CachedCompletedTabRect.Contains(Pos)) { bShowCompletedTab = true; SelectedEntryId = NAME_None; return FReply::Handled(); }
		if (CachedTrackBtnRect.Contains(Pos)) { ActivateTrackForSelected(); return FReply::Handled(); }
		if (CachedMapBtnRect.Contains(Pos)) { ShowSelectedOnMap(); return FReply::Handled(); }

		for (const FCachedListRow& Row : CachedListRows)
		{
			if (Row.Rect.Contains(Pos))
			{
				SelectedEntryId = Row.EntryId;
				return FReply::Handled();
			}
		}

		// Allow clicking the Minimap or a HUD tracked quest row outside the Questbook window
		if (!WindowRect.Contains(Pos))
		{
			if (UGameInstance* GI = Sub->GetGameInstance())
			{
				if (APlayerController* PC = GI->GetFirstLocalPlayerController())
				{
					if (AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()))
					{
						if (Hud->TryHandleHudClick(Pos, ViewSize))
						{
							return FReply::Handled();
						}
					}
				}
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (bDraggingWindow && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			bDraggingWindow = false;
			const FVector2f ViewSize(MyGeometry.GetLocalSize());
			if (UOutpostInventoryUiSubsystem* InvUi = UOutpostInventoryUiSubsystem::Get(OwnerPtr.Get()))
			{
				InvUi->SaveWindowPosition(TEXT("questbook"), WindowRect.Left / FMath::Max(1.f, ViewSize.X), WindowRect.Top / FMath::Max(1.f, ViewSize.Y));
			}
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Unhandled();
	}

	virtual int32 OnPaint(
		const FPaintArgs&,
		const FGeometry& AllottedGeometry,
		const FSlateRect&,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle&,
		bool) const override
	{
		UOutpostQuestUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !ConfigPtr || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}
		const FVector2f ViewSize(AllottedGeometry.GetLocalSize());
		if (ViewSize.X < 64.f || ViewSize.Y < 64.f) { return LayerId; }
		LastViewportSize = ViewSize;
		const float Scale = FMath::Clamp(ViewSize.Y / FMath::Max(1.f, ConfigPtr->ReferenceHeight), 0.55f, 2.5f);
		EnsureFontsForScale(Scale);

		const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		const FSlateResourceHandle WhiteHandle = Renderer->GetResourceHandle(WhiteBrush);

		// 1. Region name banner (upper third, 3 seconds, non-blocking)
		const FOutpostRegionBannerState& Banner = Sub->GetRegionBanner();
		if (Banner.IsVisible())
		{
			const float Alpha = Banner.GetAlpha();
			const float CenterX = ViewSize.X * 0.5f;
			const float TopY = ViewSize.Y * 0.21f;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			const float LineW = 280.f * Scale;
			AppendRectVerts(Transform, CenterX - LineW * 0.5f, TopY + 34.f * Scale, LineW, 1.8f * Scale, FLinearColor(1.f, 0.776f, 0.361f, 0.85f * Alpha));
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId, Banner.ActiveTitle, FontBannerBig,
				FVector2f(CenterX, TopY), 0.5f, 0.5f, FLinearColor(1.f, 0.953f, 0.831f, Alpha));
			if (!Banner.ActiveSoldierNick.IsEmpty())
			{
				DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId, Banner.ActiveSoldierNick, FontSub,
					FVector2f(CenterX, TopY + 54.f * Scale), 0.5f, 0.5f, FLinearColor(0.84f, 0.79f, 0.68f, 0.90f * Alpha));
			}
			LayerId++;
		}

		// 2. Questbook window (L / Controller View hold)
		if (bQuestbookOpen)
		{
			LayerId = PaintQuestbookWindow(AllottedGeometry, Transform, OutDrawElements, LayerId, Scale, Sub, WhiteHandle, Renderer);
		}

		return LayerId;
	}

private:
	struct FCachedListRow
	{
		FName EntryId;
		FOutpostInvRect Rect;
	};

	void UpdateWidgetHitTestVisibility()
	{
		SetVisibility(bQuestbookOpen ? EVisibility::Visible : EVisibility::HitTestInvisible);
	}

	void InitWindowRectIfNeeded() const
	{
		if (bWindowRectInitialized || !ConfigPtr) { return; }
		bWindowRectInitialized = true;
		const FVector2f View = (LastViewportSize.X > 64.f) ? LastViewportSize : FVector2f(1920.f, 1080.f);
		const float Scale = FMath::Clamp(View.Y / FMath::Max(1.f, ConfigPtr->ReferenceHeight), 0.55f, 2.5f);
		const float W = FMath::Min(ConfigPtr->DefaultQuestbookRect.Width * Scale, View.X - 32.f);
		const float H = FMath::Min(ConfigPtr->DefaultQuestbookRect.Height * Scale, View.Y - 32.f);
		WindowRect = { (View.X - W) * 0.5f, (View.Y - H) * 0.5f, W, H };

		if (const UOutpostInventoryUiSubsystem* InvUi = UOutpostInventoryUiSubsystem::Get(OwnerPtr.Get()))
		{
			float NX = 0.f, NY = 0.f;
			if (InvUi->FindSavedWindowPosition(TEXT("questbook"), NX, NY))
			{
				WindowRect.Left = FMath::Clamp(NX * View.X, 8.f, FMath::Max(8.f, View.X - W - 8.f));
				WindowRect.Top = FMath::Clamp(NY * View.Y, 8.f, FMath::Max(8.f, View.Y - H - 8.f));
			}
		}
	}

	TArray<FOutpostQuestBookEntry> GetFilteredEntries(const UOutpostQuestUiSubsystem* Sub) const
	{
		TArray<FOutpostQuestBookEntry> All;
		bool bFallback = false;
		if (Sub) { Sub->QueryQuestbookEntries(All, bFallback); }
		TArray<FOutpostQuestBookEntry> Filtered;
		for (const FOutpostQuestBookEntry& E : All)
		{
			const bool bCompleted = (E.State == EOutpostQuestBookState::Completed);
			if (bCompleted == bShowCompletedTab)
			{
				Filtered.Add(E);
			}
		}
		TArray<FOutpostQuestBookEntry> MainList, SideList;
		OutpostQuestUiRules::PartitionEntriesByCategory(Filtered, MainList, SideList);
		TArray<FOutpostQuestBookEntry> Out;
		Out.Reserve(MainList.Num() + SideList.Num());
		Out.Append(MainList);
		Out.Append(SideList);
		return Out;
	}

	void NavigateList(int32 Delta)
	{
		const TArray<FOutpostQuestBookEntry> List = GetFilteredEntries(OwnerPtr.Get());
		if (List.IsEmpty()) { return; }
		int32 Idx = List.IndexOfByPredicate([this](const FOutpostQuestBookEntry& E) { return E.EntryId == SelectedEntryId; });
		if (Idx == INDEX_NONE) { Idx = 0; }
		else { Idx = (Idx + Delta + List.Num()) % List.Num(); }
		SelectedEntryId = List[Idx].EntryId;
	}

	void ActivateTrackForSelected()
	{
		UOutpostQuestUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub) { return; }
		const TArray<FOutpostQuestBookEntry> List = GetFilteredEntries(Sub);
		const FOutpostQuestBookEntry* Sel = List.FindByPredicate([this](const FOutpostQuestBookEntry& E) { return E.EntryId == SelectedEntryId; });
		if (!Sel && !List.IsEmpty()) { Sel = &List[0]; }
		if (!Sel || Sel->State == EOutpostQuestBookState::Completed) { return; }
		UOutpostAudio::PlayUi(Sub, FName(TEXT("ui_quest_update")));
		Sub->RequestToggleTrack(Sel->EntryId, Sel->TrackSlot == 0);
	}

	void ShowSelectedOnMap()
	{
		UOutpostQuestUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub) { return; }
		const TArray<FOutpostQuestBookEntry> List = GetFilteredEntries(Sub);
		const FOutpostQuestBookEntry* Sel = List.FindByPredicate([this](const FOutpostQuestBookEntry& E) { return E.EntryId == SelectedEntryId; });
		if (!Sel) { return; }
		for (const FOutpostQuestBookStep& St : Sel->Steps)
		{
			if (!St.bCompleted && !St.Targets.IsEmpty())
			{
				Sub->ShowQuestOnMap(St.Targets[0]);
				return;
			}
		}
	}

	void LoadFonts()
	{
		if (!ConfigPtr) { return; }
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

	FSlateFontInfo MakeFont(const TSharedPtr<FStandaloneCompositeFont>& FontAsset, const FName& FaceName, float Px, float Scale) const
	{
		// Keep 1280x720 legible (>= 10.5 pt minimum)
		const float Pt = FMath::Max(10.5f, Px * Scale * 0.75f);
		const FFontOutlineSettings Out(FMath::Max(1, FMath::RoundToInt(1.3f * Scale)), FLinearColor(0.02f, 0.02f, 0.02f, 0.88f));
		return FontAsset.IsValid() ? FSlateFontInfo(FontAsset, Pt, FaceName, Out) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Pt, Out);
	}

	void EnsureFontsForScale(float Scale) const
	{
		const float Q = FMath::RoundToFloat(Scale * 40.f) / 40.f;
		if (FMath::IsNearlyEqual(CachedFontScale, Q)) { return; }
		CachedFontScale = Q;
		FontBannerBig = MakeFont(DisplayFont, TEXT("Rokkitt"), 54.f, Q);
		FontTitle = MakeFont(DisplayFont, TEXT("Rokkitt"), 30.f, Q);
		FontSub = MakeFont(DisplayFont, TEXT("Rokkitt"), 22.f, Q);
		FontBody = MakeFont(BodyFont, TEXT("LibreFranklin"), 18.f, Q);
		FontSmall = MakeFont(BodyFont, TEXT("LibreFranklin"), 15.f, Q);
	}

	static FColor ToVertColor(const FLinearColor& C, float AlphaMult = 1.f)
	{
		FLinearColor Out = C;
		Out.A = FMath::Clamp(C.A * AlphaMult, 0.f, 1.f);
		return Out.ToFColor(true);
	}

	void FlushCustomVerts(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FSlateResourceHandle& Handle) const
	{
		if (!ScratchVerts.IsEmpty() && !ScratchIndices.IsEmpty())
		{
			FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, ScratchVerts, ScratchIndices, nullptr, 0, 0, ESlateDrawEffect::None);
		}
	}

	void AppendRectVerts(const FSlateRenderTransform& T, float X, float Y, float W, float H, const FLinearColor& Col, float AlphaMult = 1.f) const
	{
		if (W <= 0.1f || H <= 0.1f || Col.A * AlphaMult <= 0.001f) { return; }
		const FColor C = ToVertColor(Col, AlphaMult);
		const SlateIndex B = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y + H), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y + H), FVector2f::ZeroVector, C));
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 1); ScratchIndices.Add(B + 2);
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 2); ScratchIndices.Add(B + 3);
	}

	void AppendRectOutline(const FSlateRenderTransform& T, float X, float Y, float W, float H, float Thick, const FLinearColor& Col, float AlphaMult = 1.f) const
	{
		AppendRectVerts(T, X, Y, W, Thick, Col, AlphaMult);
		AppendRectVerts(T, X, Y + H - Thick, W, Thick, Col, AlphaMult);
		AppendRectVerts(T, X, Y + Thick, Thick, FMath::Max(0.f, H - Thick * 2.f), Col, AlphaMult);
		AppendRectVerts(T, X + W - Thick, Y + Thick, Thick, FMath::Max(0.f, H - Thick * 2.f), Col, AlphaMult);
	}

	void AppendDiamond(const FSlateRenderTransform& T, const FVector2f& Center, float R, const FLinearColor& Fill, float AlphaMult = 1.f) const
	{
		const FColor C = ToVertColor(Fill, AlphaMult);
		const SlateIndex B = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Center + FVector2f(0.f, -R), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Center + FVector2f(R, 0.f), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Center + FVector2f(0.f, R), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Center + FVector2f(-R, 0.f), FVector2f::ZeroVector, C));
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 1); ScratchIndices.Add(B + 2);
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 2); ScratchIndices.Add(B + 3);
	}

	void AppendTexturedRect(const FSlateRenderTransform& T, float X, float Y, float W, float H) const
	{
		const SlateIndex B = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y), FVector2f(0.f, 0.f), FColor::White));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y), FVector2f(1.f, 0.f), FColor::White));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y + H), FVector2f(1.f, 1.f), FColor::White));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y + H), FVector2f(0.f, 1.f), FColor::White));
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 1); ScratchIndices.Add(B + 2);
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 2); ScratchIndices.Add(B + 3);
	}

	void DrawTextAligned(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FString& Text,
		const FSlateFontInfo& Font,
		const FVector2f& Anchor,
		float AlignX,
		float AlignY,
		const FLinearColor& Color) const
	{
		if (Text.IsEmpty()) { return; }
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2f Sz(Measure->Measure(Text, Font));
		const FVector2f Pos(Anchor.X - Sz.X * AlignX, Anchor.Y - Sz.Y * AlignY);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId, Geom.ToPaintGeometry(Sz, FSlateLayoutTransform(Pos)), Text, Font, ESlateDrawEffect::None, Color);
	}

	int32 PaintQuestbookWindow(
		const FGeometry& Geom,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		float Scale,
		const UOutpostQuestUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		InitWindowRectIfNeeded();
		const bool bGerman = OutpostQuestUiRules::IsGermanCultureActive();
		auto Pick = [bGerman](const FString& En, const FString& De) -> const FString& { return (bGerman && !De.IsEmpty()) ? De : En; };

		const FLinearColor Bg(0.055f, 0.051f, 0.047f, 0.95f);
		const FLinearColor HeadBg(0.086f, 0.078f, 0.071f, 0.98f);
		const FLinearColor SlotBg(0.094f, 0.086f, 0.078f, 0.92f);
		const FLinearColor Border(0.435f, 0.400f, 0.345f, 1.f);
		const FLinearColor Gold(1.f, 0.776f, 0.361f, 1.f);
		const FLinearColor Ink(0.925f, 0.886f, 0.784f, 1.f);
		const FLinearColor InkBright(1.f, 0.953f, 0.831f, 1.f);
		const FLinearColor Dim(0.71f, 0.667f, 0.569f, 1.f);
		const FLinearColor DoneCol(0.451f, 0.878f, 0.537f, 1.f);

		const float HeaderH = 44.f * Scale;
		CachedHeaderRect = { WindowRect.Left, WindowRect.Top, WindowRect.Width, HeaderH };
		CachedCloseRect = { WindowRect.Right() - 38.f * Scale, WindowRect.Top + 6.f * Scale, 32.f * Scale, 32.f * Scale };
		CachedTrackBtnRect = {};
		CachedMapBtnRect = {};
		CachedListRows.Reset();

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(T, WindowRect.Left, WindowRect.Top, WindowRect.Width, WindowRect.Height, Bg);
		AppendRectVerts(T, CachedHeaderRect.Left, CachedHeaderRect.Top, CachedHeaderRect.Width, CachedHeaderRect.Height, HeadBg);
		AppendRectOutline(T, WindowRect.Left, WindowRect.Top, WindowRect.Width, WindowRect.Height, 2.f * Scale, Gold);
		AppendRectOutline(T, CachedCloseRect.Left, CachedCloseRect.Top, CachedCloseRect.Width, CachedCloseRect.Height, 1.3f * Scale, Border);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		DrawTextAligned(Geom, OutDrawElements, LayerId,
			OutpostQuestUiRules::GetLocalizedText(TEXT("WinQuestbook"), TEXT("Quests")).ToString(),
			FontTitle, FVector2f(WindowRect.Left + 16.f * Scale, WindowRect.Top + HeaderH * 0.5f), 0.f, 0.5f, InkBright);
		DrawTextAligned(Geom, OutDrawElements, LayerId++, TEXT("X"), FontBody,
			FVector2f(CachedCloseRect.Left + CachedCloseRect.Width * 0.5f, CachedCloseRect.Top + CachedCloseRect.Height * 0.5f), 0.5f, 0.5f, InkBright);

		// Left column (36%): Active/Completed tabs + quest list with unified 1..3 numbered diamonds
		const float Pad = 16.f * Scale;
		const float BodyTop = WindowRect.Top + HeaderH + Pad;
		const float BodyH = WindowRect.Height - HeaderH - Pad * 2.f;
		const float LeftW = WindowRect.Width * 0.35f;
		const float RightX = WindowRect.Left + Pad + LeftW + Pad;
		const float RightW = WindowRect.Right() - Pad - RightX;

		const float TabW = (LeftW - 6.f * Scale) * 0.5f;
		const float TabH = 30.f * Scale;
		CachedActiveTabRect = { WindowRect.Left + Pad, BodyTop, TabW, TabH };
		CachedCompletedTabRect = { WindowRect.Left + Pad + TabW + 6.f * Scale, BodyTop, TabW, TabH };

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(T, CachedActiveTabRect.Left, CachedActiveTabRect.Top, TabW, TabH, !bShowCompletedTab ? FLinearColor(0.26f, 0.20f, 0.11f, 1.f) : SlotBg);
		AppendRectOutline(T, CachedActiveTabRect.Left, CachedActiveTabRect.Top, TabW, TabH, 1.4f * Scale, !bShowCompletedTab ? Gold : Border);
		AppendRectVerts(T, CachedCompletedTabRect.Left, CachedCompletedTabRect.Top, TabW, TabH, bShowCompletedTab ? FLinearColor(0.26f, 0.20f, 0.11f, 1.f) : SlotBg);
		AppendRectOutline(T, CachedCompletedTabRect.Left, CachedCompletedTabRect.Top, TabW, TabH, 1.4f * Scale, bShowCompletedTab ? Gold : Border);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		DrawTextAligned(Geom, OutDrawElements, LayerId,
			OutpostQuestUiRules::GetLocalizedText(TEXT("TabActive"), TEXT("Active")).ToString(),
			FontSmall, FVector2f(CachedActiveTabRect.Left + TabW * 0.5f, BodyTop + TabH * 0.5f), 0.5f, 0.5f, !bShowCompletedTab ? Gold : Ink);
		DrawTextAligned(Geom, OutDrawElements, LayerId++,
			OutpostQuestUiRules::GetLocalizedText(TEXT("TabCompleted"), TEXT("Completed")).ToString(),
			FontSmall, FVector2f(CachedCompletedTabRect.Left + TabW * 0.5f, BodyTop + TabH * 0.5f), 0.5f, 0.5f, bShowCompletedTab ? Gold : Ink);

		const TArray<FOutpostQuestBookEntry> Entries = GetFilteredEntries(Sub);
		if (SelectedEntryId.IsNone() && !Entries.IsEmpty())
		{
			SelectedEntryId = Entries[0].EntryId;
		}
		const FOutpostQuestBookEntry* Selected = Entries.FindByPredicate([this](const FOutpostQuestBookEntry& E) { return E.EntryId == SelectedEntryId; });
		if (!Selected && !Entries.IsEmpty()) { Selected = &Entries[0]; SelectedEntryId = Selected->EntryId; }

		float LY = BodyTop + TabH + 12.f * Scale;
		if (Entries.IsEmpty())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId++,
				OutpostQuestUiRules::GetLocalizedText(TEXT("NoQuestsYet"), TEXT("No quests recorded yet.")).ToString(),
				FontBody, FVector2f(WindowRect.Left + Pad, LY), 0.f, 0.f, Dim);
		}
		else
		{
			TArray<FOutpostQuestBookEntry> MainEntries, SideEntries;
			OutpostQuestUiRules::PartitionEntriesByCategory(Entries, MainEntries, SideEntries);

			auto PaintSection = [&](const FString& SectionTitle, const TArray<FOutpostQuestBookEntry>& SectionList, bool bSectionIsMain)
			{
				if (SectionList.IsEmpty() || LY + 24.f * Scale > WindowRect.Bottom() - Pad)
				{
					return;
				}
				// Section heading (Main vs Side quests clearly separated)
				DrawTextAligned(Geom, OutDrawElements, LayerId++, SectionTitle, FontSmall,
					FVector2f(WindowRect.Left + Pad + 2.f * Scale, LY + 10.f * Scale), 0.f, 0.5f, bSectionIsMain ? Gold : Dim);
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, WindowRect.Left + Pad, LY + 21.f * Scale, LeftW, 1.f * Scale, bSectionIsMain ? FLinearColor(0.65f, 0.50f, 0.24f, 0.7f) : Border);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
				LY += 26.f * Scale;

				for (const FOutpostQuestBookEntry& E : SectionList)
				{
					if (LY + 54.f * Scale > WindowRect.Bottom() - Pad) { break; }
					const FOutpostInvRect RowR{ WindowRect.Left + Pad, LY, LeftW, 50.f * Scale };
					CachedListRows.Add({ E.EntryId, RowR });
					const bool bSel = (Selected && Selected->EntryId == E.EntryId);

					ScratchVerts.Reset();
					ScratchIndices.Reset();
					AppendRectVerts(T, RowR.Left, RowR.Top, RowR.Width, RowR.Height, bSel ? FLinearColor(0.24f, 0.19f, 0.11f, 0.95f) : SlotBg);
					AppendRectOutline(T, RowR.Left, RowR.Top, RowR.Width, RowR.Height, bSel ? 2.f * Scale : 1.1f * Scale, bSel ? Gold : Border);

					// Diamond badge (gold solid for main quest, dark with light border for side quest)
					const FVector2f DiaC(RowR.Left + 22.f * Scale, RowR.Top + RowR.Height * 0.5f);
					if (bSectionIsMain)
					{
						AppendDiamond(T, DiaC, 12.f * Scale, Gold);
					}
					else
					{
						AppendDiamond(T, DiaC, 13.f * Scale, Ink);
						AppendDiamond(T, DiaC, 10.f * Scale, FLinearColor(0.08f, 0.075f, 0.07f, 1.f));
					}
					FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

					if (E.TrackSlot >= 1 && E.TrackSlot <= 3)
					{
						DrawTextAligned(Geom, OutDrawElements, LayerId, FString::FromInt(E.TrackSlot), FontSmall,
							DiaC, 0.5f, 0.5f, bSectionIsMain ? FLinearColor(0.04f, 0.03f, 0.02f, 1.f) : InkBright);
					}
					DrawTextAligned(Geom, OutDrawElements, LayerId++, Pick(E.TitleEn, E.TitleDe), FontBody,
						FVector2f(RowR.Left + 44.f * Scale, RowR.Top + RowR.Height * 0.5f), 0.f, 0.5f, bSel ? Gold : InkBright);
					LY += 56.f * Scale;
				}
				LY += 8.f * Scale;
			};

			PaintSection(
				OutpostQuestUiRules::GetLocalizedText(TEXT("SectionMain"), TEXT("Main")).ToString(),
				MainEntries,
				true);
			PaintSection(
				OutpostQuestUiRules::GetLocalizedText(TEXT("SectionSide"), TEXT("Side")).ToString(),
				SideEntries,
				false);
		}

		// Right detail pane: place banner, giver portrait + quote (<= 3 short sentences), steps, reward, Track + Show on Map
		if (Selected)
		{
			float RY = BodyTop;
			const float PlaceH = 156.f * Scale;
			if (const FSlateBrush* PlaceBrush = Sub->FindPlaceBrush(Selected->PlaceImageId))
			{
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendTexturedRect(T, RightX, RY, RightW, PlaceH);
				FlushCustomVerts(OutDrawElements, LayerId++, Renderer->GetResourceHandle(*PlaceBrush));
			}
			else
			{
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, RightX, RY, RightW, PlaceH, SlotBg);
				AppendRectOutline(T, RightX, RY, RightW, PlaceH, 1.2f * Scale, Border);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			}
			// Bottom shade on place image for quest title & place name
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, RightX, RY + PlaceH - 54.f * Scale, RightW, 54.f * Scale, FLinearColor(0.03f, 0.028f, 0.025f, 0.80f));
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Pick(Selected->TitleEn, Selected->TitleDe), FontTitle,
				FVector2f(RightX + 14.f * Scale, RY + PlaceH - 36.f * Scale), 0.f, 0.5f, InkBright);
			const FString PlaceTxt = Pick(Selected->PlaceNameEn, Selected->PlaceNameDe);
			if (!PlaceTxt.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, PlaceTxt, FontSmall,
					FVector2f(RightX + 14.f * Scale, RY + PlaceH - 14.f * Scale), 0.f, 0.5f, Gold);
			}
			LayerId++;
			RY += PlaceH + 14.f * Scale;

			// Giver portrait + name + summary
			float TextX = RightX;
			if (const FSlateBrush* PortBrush = Sub->FindPortraitBrush(Selected->GiverId))
			{
				const float PSz = 68.f * Scale;
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendTexturedRect(T, RightX, RY, PSz, PSz);
				FlushCustomVerts(OutDrawElements, LayerId++, Renderer->GetResourceHandle(*PortBrush));
				TextX = RightX + PSz + 12.f * Scale;
			}
			const FString GiverTxt = Pick(Selected->GiverEn, Selected->GiverDe);
			if (!GiverTxt.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId++, GiverTxt, FontSub, FVector2f(TextX, RY), 0.f, 0.f, Gold);
			}
			const FString SummaryTxt = Pick(Selected->SummaryEn, Selected->SummaryDe);
			if (!SummaryTxt.IsEmpty())
			{
				// Word-wrap summary up to 3 lines
				const float MaxW = FMath::Max(120.f, (RightX + RightW) - TextX);
				const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
				TArray<FString> Words;
				SummaryTxt.ParseIntoArrayWS(Words);
				FString Line;
				float SumY = RY + 26.f * Scale;
				int32 LinesDrawn = 0;
				for (const FString& W : Words)
				{
					const FString Cand = Line.IsEmpty() ? W : (Line + TEXT(" ") + W);
					if (!Line.IsEmpty() && Measure->Measure(Cand, FontBody).X > MaxW)
					{
						DrawTextAligned(Geom, OutDrawElements, LayerId, Line, FontBody, FVector2f(TextX, SumY), 0.f, 0.f, Ink);
						SumY += 22.f * Scale;
						Line = W;
						if (++LinesDrawn >= 3) { break; }
					}
					else { Line = Cand; }
				}
				if (!Line.IsEmpty() && LinesDrawn < 3)
				{
					DrawTextAligned(Geom, OutDrawElements, LayerId, Line, FontBody, FVector2f(TextX, SumY), 0.f, 0.f, Ink);
				}
				LayerId++;
			}
			RY += 96.f * Scale;

			// Steps list
			const FString OrderHint = Pick(Selected->OrderHintEn, Selected->OrderHintDe);
			const FString StepsHead = OrderHint.IsEmpty()
				? OutpostQuestUiRules::GetLocalizedText(TEXT("StepsHeading"), TEXT("Steps")).ToString()
				: FString::Printf(TEXT("%s — %s"), *OutpostQuestUiRules::GetLocalizedText(TEXT("StepsHeading"), TEXT("Steps")).ToString(), *OrderHint);
			DrawTextAligned(Geom, OutDrawElements, LayerId++, StepsHead, FontSub, FVector2f(RightX, RY), 0.f, 0.f, Gold);
			RY += 28.f * Scale;

			for (const FOutpostQuestBookStep& St : Selected->Steps)
			{
				if (RY + 26.f * Scale > WindowRect.Bottom() - 108.f * Scale) { break; }
				FString StepLine = Pick(St.LabelEn, St.LabelDe);
				if (St.ProgressRequired > 1)
				{
					StepLine += FString::Printf(TEXT(" (%d / %d)"), St.ProgressCurrent, St.ProgressRequired);
				}
				const FString Prefix = St.bCompleted ? TEXT("[✓] ") : (St.bActionable ? TEXT("◆ ") : TEXT("· "));
				DrawTextAligned(Geom, OutDrawElements, LayerId++, Prefix + StepLine, FontBody,
					FVector2f(RightX + 4.f * Scale, RY), 0.f, 0.f, St.bCompleted ? DoneCol : (St.bActionable ? InkBright : Dim));
				RY += 26.f * Scale;
			}

			// Reward
			const FString RewardTxt = Pick(Selected->RewardEn, Selected->RewardDe);
			if (!RewardTxt.IsEmpty())
			{
				RY += 8.f * Scale;
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					FString::Printf(TEXT("%s: %s"), *OutpostQuestUiRules::GetLocalizedText(TEXT("RewardHeading"), TEXT("Reward")).ToString(), *RewardTxt),
					FontBody, FVector2f(RightX, RY), 0.f, 0.f, Gold);
			}

			// Action buttons at bottom of detail pane: Track/Untrack (names replaced quest when full!) + Show on Map
			if (Selected->State == EOutpostQuestBookState::Active)
			{
				const float BtnH = 38.f * Scale;
				const float BtnY = WindowRect.Bottom() - Pad - BtnH;
				const float TrackW = FMath::Min(380.f * Scale, RightW * 0.62f);
				const float MapW = FMath::Min(210.f * Scale, RightW - TrackW - 12.f * Scale);
				CachedTrackBtnRect = { RightX, BtnY, TrackW, BtnH };
				CachedMapBtnRect = { RightX + TrackW + 12.f * Scale, BtnY, MapW, BtnH };

				FString TrackLabel;
				if (Selected->TrackSlot > 0)
				{
					TrackLabel = OutpostQuestUiRules::GetLocalizedText(TEXT("BtnUntrack"), TEXT("Stop tracking")).ToString();
				}
				else
				{
					FString ReplacedTitle;
					if (Sub->QueryTrackReplaceCandidate(Selected->EntryId, ReplacedTitle))
					{
						TrackLabel = FText::Format(
							OutpostQuestUiRules::GetLocalizedText(TEXT("BtnTrackReplaces"), TEXT("Track (replaces {0})")),
							FText::FromString(ReplacedTitle)).ToString();
					}
					else
					{
						TrackLabel = OutpostQuestUiRules::GetLocalizedText(TEXT("BtnTrack"), TEXT("Track")).ToString();
					}
				}

				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, CachedTrackBtnRect.Left, CachedTrackBtnRect.Top, TrackW, BtnH, FLinearColor(0.24f, 0.19f, 0.10f, 1.f));
				AppendRectOutline(T, CachedTrackBtnRect.Left, CachedTrackBtnRect.Top, TrackW, BtnH, 1.6f * Scale, Gold);
				AppendRectVerts(T, CachedMapBtnRect.Left, CachedMapBtnRect.Top, MapW, BtnH, SlotBg);
				AppendRectOutline(T, CachedMapBtnRect.Left, CachedMapBtnRect.Top, MapW, BtnH, 1.4f * Scale, Border);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

				DrawTextAligned(Geom, OutDrawElements, LayerId, TrackLabel, FontSmall,
					FVector2f(CachedTrackBtnRect.Left + TrackW * 0.5f, BtnY + BtnH * 0.5f), 0.5f, 0.5f, Gold);
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					OutpostQuestUiRules::GetLocalizedText(TEXT("BtnShowOnMap"), TEXT("Show on map")).ToString(),
					FontSmall, FVector2f(CachedMapBtnRect.Left + MapW * 0.5f, BtnY + BtnH * 0.5f), 0.5f, 0.5f, Ink);
			}
		}

		if (Sub->IsUsingGamepad())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId++,
				OutpostQuestUiRules::GetLocalizedText(TEXT("HintQuestPad"), TEXT("[D-Pad] Select  [A] Track/Untrack  [X] Show on map  [LB/RB] Tab  [B] Close")).ToString(),
				FontSmall, FVector2f(WindowRect.Left + WindowRect.Width * 0.5f, WindowRect.Bottom() + 14.f * Scale), 0.5f, 0.f, InkBright);
		}
		return LayerId;
	}

	TWeakObjectPtr<UOutpostQuestUiSubsystem> OwnerPtr;
	const FOutpostQuestUiConfig* ConfigPtr = nullptr;

	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;

	bool bQuestbookOpen = false;
	bool bShowCompletedTab = false;
	mutable FName SelectedEntryId = NAME_None;
	bool bDraggingWindow = false;
	FVector2f DragOffset = FVector2f::ZeroVector;
	mutable bool bWindowRectInitialized = false;
	mutable FOutpostInvRect WindowRect;

	float PadLeftY = 0.f;
	int32 HeldPadDir = 0;
	double NextPadRepeatTime = 0.0;

	mutable FVector2f LastViewportSize = FVector2f(1920.f, 1080.f);
	mutable float CachedFontScale = -1.f;
	mutable FSlateFontInfo FontBannerBig;
	mutable FSlateFontInfo FontTitle;
	mutable FSlateFontInfo FontSub;
	mutable FSlateFontInfo FontBody;
	mutable FSlateFontInfo FontSmall;

	mutable FOutpostInvRect CachedHeaderRect;
	mutable FOutpostInvRect CachedCloseRect;
	mutable FOutpostInvRect CachedActiveTabRect;
	mutable FOutpostInvRect CachedCompletedTabRect;
	mutable FOutpostInvRect CachedTrackBtnRect;
	mutable FOutpostInvRect CachedMapBtnRect;
	mutable TArray<FCachedListRow> CachedListRows;

	mutable TArray<FSlateVertex> ScratchVerts;
	mutable TArray<SlateIndex> ScratchIndices;
};

// ---------------------------------------------------------------------------
// UOutpostQuestUiSubsystem
// ---------------------------------------------------------------------------

UOutpostQuestUiSubsystem* UOutpostQuestUiSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostQuestUiSubsystem>() : nullptr;
}

void UOutpostQuestUiSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostSettings>();
	Collection.InitializeDependency<UOutpostQuestData>();

	FString Err;
	if (!OutpostQuestUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/quest_ui.json"), Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost quest ui: %s"), *Err);
	}
	OutpostQuestUiRules::RegisterLocalization(Config);
	LoadResources();

	if (FSlateApplication::IsInitialized() && !IsRunningDedicatedServer())
	{
		InputProcessor = MakeShared<FOutpostQuestUiInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 2);
		AppActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &UOutpostQuestUiSubsystem::OnApplicationActivationChanged);
	}
	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostQuestUiSubsystem::OnWorldBeginTearDown);
}

void UOutpostQuestUiSubsystem::Deinitialize()
{
	ReleaseInputLock();
	UnbindRouterQuestsHold();
	UnbindQuestStateEvents();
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
	PlaceBrushes.Reset();
	PortraitBrushes.Reset();
	Super::Deinitialize();
}

void UOutpostQuestUiSubsystem::LoadResources()
{
	LoadedTextures.Reset();
	PlaceBrushes.Reset();
	PortraitBrushes.Reset();
	if (IsRunningDedicatedServer() || IsRunningCommandlet()) { return; }

	TMap<FString, FSlateBrush> PathCache;
	auto LoadMap = [this, &PathCache](const TArray<FOutpostQuestUiImageEntry>& List, TMap<FName, FSlateBrush>& Dest)
	{
		for (const FOutpostQuestUiImageEntry& Entry : List)
		{
			if (Entry.Id.IsEmpty() || Entry.ImagePath.IsEmpty()) { continue; }
			if (const FSlateBrush* Cached = PathCache.Find(Entry.ImagePath))
			{
				Dest.Add(FName(*Entry.Id), *Cached);
				continue;
			}
			const FString FullPath = FPaths::ProjectContentDir() / Entry.ImagePath;
			if (!IFileManager::Get().FileExists(*FullPath)) { continue; }
			UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FullPath);
			if (!Tex) { continue; }
			Tex->AddressX = TA_Clamp;
			Tex->AddressY = TA_Clamp;
			Tex->SRGB = true;
			Tex->UpdateResource();
			LoadedTextures.Add(Tex);

			FSlateBrush B;
			B.DrawAs = ESlateBrushDrawType::Image;
			B.Tiling = ESlateBrushTileType::NoTile;
			B.SetResourceObject(Tex);
			B.SetImageSize(FVector2f(static_cast<float>(Tex->GetSizeX()), static_cast<float>(Tex->GetSizeY())));
			PathCache.Add(Entry.ImagePath, B);
			Dest.Add(FName(*Entry.Id), B);
		}
	};
	LoadMap(Config.PlaceImages, PlaceBrushes);
	LoadMap(Config.PortraitImages, PortraitBrushes);
}

void UOutpostQuestUiSubsystem::EnsureWidgetAttached()
{
	if (QuestUiWidget.IsValid() || !FSlateApplication::IsInitialized()) { return; }
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	UGameViewportClient* ViewportClient = World->GetGameViewport();
	if (!ViewportClient) { return; }

	QuestUiWidget = SNew(SOutpostQuestUiWidget).OwnerSubsystem(this).Config(&Config);
	// ZOrder 36 places Questbook/RegionBanner/EndScreen above combat HUD (10) & Inventory (35), below Main/Escape Menu (50).
	ViewportClient->AddViewportWidgetContent(QuestUiWidget.ToSharedRef(), 36);
}

void UOutpostQuestUiSubsystem::RemoveWidget()
{
	if (!QuestUiWidget.IsValid()) { return; }
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			if (UGameViewportClient* ViewportClient = World->GetGameViewport())
			{
				ViewportClient->RemoveViewportWidgetContent(QuestUiWidget.ToSharedRef());
			}
		}
	}
	QuestUiWidget.Reset();
}

FString UOutpostQuestUiSubsystem::ResolveLocalPlayerKey() const
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	return PC ? UOutpostQuestSubsystem::ResolvePlayerKey(PC) : FString();
}

void UOutpostQuestUiSubsystem::BindQuestStateEventsIfNeeded()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	AOutpostQuestState* State = World ? AOutpostQuestState::Find(World) : nullptr;
	if (State == BoundQuestState.Get()) { return; }
	UnbindQuestStateEvents();
	if (!State) { return; }
	BoundQuestState = State;
	QuestStateChangedHandle = State->OnQuestStateChanged().AddLambda([this]()
	{
		// Live paint reads updated quest data directly from QuestSubsystem / QuestState.
	});
}

void UOutpostQuestUiSubsystem::UnbindQuestStateEvents()
{
	if (AOutpostQuestState* State = BoundQuestState.Get())
	{
		if (QuestStateChangedHandle.IsValid()) { State->OnQuestStateChanged().Remove(QuestStateChangedHandle); }
	}
	QuestStateChangedHandle.Reset();
	BoundQuestState.Reset();
}

void UOutpostQuestUiSubsystem::BindRouterQuestsHoldIfNeeded()
{
	if (RouterQuestsHandle.IsValid()) { return; }
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostInputRouter* Router = GI->GetSubsystem<UOutpostInputRouter>())
		{
			RouterQuestsHandle = Router->BindActionPressed(FName(TEXT("Quests")), [this]()
			{
				// Controller View-hold (0.35s) triggers "Quests" via UOutpostInputRouter; respect unified UI focus stack.
				if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this); Menu && !Menu->CanUiLayerReceiveInput(EOutpostUiLayer::Questbook))
				{
					return;
				}
				SetLastInputWasGamepad(true);
				ToggleQuestbook();
			});
		}
	}
}

void UOutpostQuestUiSubsystem::UnbindRouterQuestsHold()
{
	if (!RouterQuestsHandle.IsValid()) { return; }
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostInputRouter* Router = GI->GetSubsystem<UOutpostInputRouter>())
		{
			Router->UnbindAction(FName(TEXT("Quests")), RouterQuestsHandle);
		}
	}
	RouterQuestsHandle.Reset();
}

void UOutpostQuestUiSubsystem::QueryQuestbookEntries(TArray<FOutpostQuestBookEntry>& OutEntries, bool& OutIsClientFallback) const
{
	OutEntries.Reset();
	OutIsClientFallback = false;

	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World) { return; }
	const FString PlayerKey = ResolveLocalPlayerKey();

	// Primary path: authority / solo world has full Questbook entries (active + completed + steps + giver + place + reward).
	if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->GetQuestbookEntries(PlayerKey, OutEntries);
		if (!OutEntries.IsEmpty())
		{
			return;
		}
	}

	// Remote-client fallback: synthesize entries from replicated TrackedQuests until full client Questbook replication lands.
	if (const AOutpostQuestState* QuestState = AOutpostQuestState::Find(World))
	{
		const FOutpostReplicatedQuestSummary* Summary = !PlayerKey.IsEmpty() ? QuestState->FindPlayerSummary(PlayerKey) : nullptr;
		if (!Summary && PlayerKey.IsEmpty() && QuestState->GetPlayerSummaries().Num() == 1)
		{
			Summary = &QuestState->GetPlayerSummaries()[0];
		}
		if (Summary)
		{
			OutIsClientFallback = true;
			for (const FOutpostTrackedQuestRef& Ref : Summary->TrackedQuests)
			{
				OutEntries.Add(OutpostQuestUiRules::MakeClientFallbackEntry(Ref));
			}
		}
	}
}

bool UOutpostQuestUiSubsystem::QueryTrackReplaceCandidate(FName EntryId, FString& OutReplacedTitle) const
{
	OutReplacedTitle.Empty();
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || EntryId.IsNone()) { return false; }
	const FString PlayerKey = ResolveLocalPlayerKey();
	const bool bGerman = OutpostQuestUiRules::IsGermanCultureActive();

	if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		FName ReplacedId = NAME_None;
		if (QuestSys->GetTrackReplaceCandidate(PlayerKey, EntryId, ReplacedId) && !ReplacedId.IsNone())
		{
			TArray<FOutpostQuestBookEntry> All;
			QuestSys->GetQuestbookEntries(PlayerKey, All);
			for (const FOutpostQuestBookEntry& E : All)
			{
				if (E.EntryId == ReplacedId)
				{
					OutReplacedTitle = (bGerman && !E.TitleDe.IsEmpty()) ? E.TitleDe : E.TitleEn;
					return true;
				}
			}
			OutReplacedTitle = ReplacedId.ToString();
			return true;
		}
		return false;
	}

	// Client-side fallback using replicated TrackedQuests + pure OutpostQuestRules::FindTrackReplaceCandidate
	if (const AOutpostQuestState* QuestState = AOutpostQuestState::Find(World))
	{
		const FOutpostReplicatedQuestSummary* Summary = !PlayerKey.IsEmpty() ? QuestState->FindPlayerSummary(PlayerKey) : nullptr;
		if (Summary)
		{
			TArray<FName> TrackedIds;
			TMap<FName, bool> MainFlags;
			for (const FOutpostTrackedQuestRef& Ref : Summary->TrackedQuests)
			{
				TrackedIds.Add(Ref.EntryId);
				MainFlags.Add(Ref.EntryId, Ref.bIsMain);
			}
			FName ReplacedId = NAME_None;
			if (OutpostQuestRules::FindTrackReplaceCandidate(TrackedIds, EntryId, [&](FName Id)
			{
				const bool* bM = MainFlags.Find(Id);
				return bM ? *bM : false;
			}, ReplacedId) && !ReplacedId.IsNone())
			{
				for (const FOutpostTrackedQuestRef& Ref : Summary->TrackedQuests)
				{
					if (Ref.EntryId == ReplacedId)
					{
						OutReplacedTitle = (bGerman && !Ref.TitleDe.IsEmpty()) ? Ref.TitleDe : Ref.TitleEn;
						return true;
					}
				}
				OutReplacedTitle = ReplacedId.ToString();
				return true;
			}
		}
	}
	return false;
}

void UOutpostQuestUiSubsystem::RequestToggleTrack(FName EntryId, bool bTrack)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || EntryId.IsNone()) { return; }

	// Prefer replicated Server RPC on AOutpostPlayerController (works on multiplayer clients and host).
	if (AOutpostPlayerController* OutpostPC = Cast<AOutpostPlayerController>(GI->GetFirstLocalPlayerController(World)))
	{
		if (UOutpostQuestControllerComponent* Comp = OutpostPC->GetQuestControllerComponent())
		{
			Comp->RequestSetQuestTracked(EntryId, bTrack);
			return;
		}
	}
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->RequestSetQuestTracked(ResolveLocalPlayerKey(), EntryId, bTrack);
	}
}

void UOutpostQuestUiSubsystem::ShowQuestOnMap(const FOutpostQuestTargetInfo& Target)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr)
	{
		CloseQuestbook();
		Hud->OpenWorldMapAtLocation(FVector2f(static_cast<float>(Target.LocationCm.X), static_cast<float>(Target.LocationCm.Y)));
	}
}

const FSlateBrush* UOutpostQuestUiSubsystem::FindPlaceBrush(FName PlaceImageId) const
{
	return PlaceBrushes.Find(PlaceImageId);
}

const FSlateBrush* UOutpostQuestUiSubsystem::FindPortraitBrush(FName GiverId) const
{
	return PortraitBrushes.Find(GiverId);
}

bool UOutpostQuestUiSubsystem::IsQuestbookOpen() const
{
	return QuestUiWidget.IsValid() && QuestUiWidget->IsQuestbookOpen();
}

TSharedPtr<SWidget> UOutpostQuestUiSubsystem::GetFocusWidget() const
{
	return QuestUiWidget;
}

void UOutpostQuestUiSubsystem::ToggleQuestbook()
{
	EnsureWidgetAttached();
	if (!QuestUiWidget.IsValid()) { return; }
	if (QuestUiWidget->IsQuestbookOpen()) { CloseQuestbook(); }
	else { OpenQuestbookToEntry(NAME_None); }
}

void UOutpostQuestUiSubsystem::OpenQuestbookToEntry(FName EntryId)
{
	EnsureWidgetAttached();
	if (!QuestUiWidget.IsValid()) { return; }
	QuestUiWidget->OpenQuestbook(EntryId);
	UpdateInputMode();
}

void UOutpostQuestUiSubsystem::CloseQuestbook()
{
	if (QuestUiWidget.IsValid())
	{
		QuestUiWidget->CloseQuestbook();
	}
	UpdateInputMode();
}

bool UOutpostQuestUiSubsystem::CloseTopmost()
{
	if (IsQuestbookOpen())
	{
		CloseQuestbook();
		return true;
	}
	return false;
}

void UOutpostQuestUiSubsystem::ReleaseInputLock()
{
	if (!bInputLockApplied) { return; }
	bInputLockApplied = false;
	if (APlayerController* PC = LockedPC.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	LockedPC.Reset();
}

void UOutpostQuestUiSubsystem::UpdateInputMode()
{
	// Delegate focus/cursor ownership to the unified UI stack so closing Questbook restores any layer below.
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
	{
		if (IsQuestbookOpen())
		{
			OnResetGameplayInput.Broadcast();
			Menu->PushUiLayer(EOutpostUiLayer::Questbook);
		}
		else
		{
			ReleaseInputLock();
			Menu->PopUiLayer(EOutpostUiLayer::Questbook);
		}
		return;
	}
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		if (!IsAnyModalOrWindowOpen()) { ReleaseInputLock(); }
		return;
	}
	if (!IsAnyModalOrWindowOpen())
	{
		ReleaseInputLock();
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(false);
		return;
	}
	OnResetGameplayInput.Broadcast();
	if (!bInputLockApplied || LockedPC.Get() != PC)
	{
		ReleaseInputLock();
		PC->FlushPressedKeys();
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		LockedPC = PC;
		bInputLockApplied = true;
	}
	FInputModeUIOnly Mode;
	if (QuestUiWidget.IsValid())
	{
		Mode.SetWidgetToFocus(QuestUiWidget);
	}
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
	if (QuestUiWidget.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(QuestUiWidget, EFocusCause::SetDirectly);
	}
}

void UOutpostQuestUiSubsystem::OnApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive && QuestUiWidget.IsValid())
	{
		QuestUiWidget->ResetTransientState();
	}
}

void UOutpostQuestUiSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) { return; }
	OnResetGameplayInput.Broadcast();
	ReleaseInputLock();
	UnbindQuestStateEvents();
	RemoveWidget();
}

bool UOutpostQuestUiSubsystem::HandlePreKeyDown(const FKeyEvent& KeyEvent)
{
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this); Menu && Menu->IsMenuOpen())
	{
		return false;
	}
	if (!QuestUiWidget.IsValid()) { EnsureWidgetAttached(); }
	return QuestUiWidget.IsValid() ? QuestUiWidget->ProcessPreKeyDown(KeyEvent) : false;
}

bool UOutpostQuestUiSubsystem::HandlePreAnalog(const FAnalogInputEvent& AnalogEvent)
{
	return (IsAnyModalOrWindowOpen() && QuestUiWidget.IsValid()) ? QuestUiWidget->ProcessPreAnalog(AnalogEvent) : false;
}

void UOutpostQuestUiSubsystem::Tick(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld()) { return; }

	EnsureWidgetAttached();
	BindQuestStateEventsIfNeeded();
	BindRouterQuestsHoldIfNeeded();

	// Update 3-second combat-deferred region name banner from HUD map layer & position
	const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
	if (APlayerController* PC = GI->GetFirstLocalPlayerController(World))
	{
		const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(PC);
		const bool bInCombat = Inv && Inv->IsInCombat();
		const bool bGerman = OutpostQuestUiRules::IsGermanCultureActive();
		if (const AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()))
		{
			const FOutpostHudSnapshot& Snap = Hud->GetSnapshot();
			if (Snap.bValid && Snap.bUsingGraybox && !Hud->IsEndingScreenOpen() && (!Menu || !Menu->IsMenuOpen()))
			{
				const FName ZoneKey = OutpostQuestUiRules::ResolveRegionZoneKey(Snap.ActiveMapLayer, Snap.PlayerWorldXYCm);
				RegionBanner.NotifyRegion(ZoneKey, bInCombat, Config, bGerman);
			}
		}
		RegionBanner.Tick(DeltaTime, bInCombat, Config, bGerman);
	}

	if (QuestUiWidget.IsValid())
	{
		QuestUiWidget->StepTick(DeltaTime);
	}
}

bool UOutpostQuestUiSubsystem::IsTickable() const
{
	return !IsTemplate() && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

TStatId UOutpostQuestUiSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostQuestUiSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostQuestUiSubsystem::GetTickableGameObjectWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}
