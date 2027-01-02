#include "OutpostDeathUi.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostQuestUi.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const FString DeathUiLocNamespace = TEXT("Outpost.DeathUi");

	struct FDeathRect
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
}

// ---------------------------------------------------------------------------
// OutpostDeathUiRules
// ---------------------------------------------------------------------------

namespace OutpostDeathUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostDeathUiConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
			return false;
		}
		FOutpostDeathUiConfig Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, false, &Reason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid death_ui.json: %s"), *Reason.ToString()); }
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void RegisterLocalization(const FOutpostDeathUiConfig& Config)
	{
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostDeathLocEntry& E : Config.Localization)
		{
			if (E.Key.IsEmpty() || E.En.IsEmpty()) { continue; }
			FPolyglotTextData Poly(ELocalizedTextSourceCategory::Game, DeathUiLocNamespace, E.Key, E.En, TEXT("en"));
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
		if (FText::FindTextInLiveTable_Advanced(DeathUiLocNamespace, Key, OutText))
		{
			return OutText;
		}
		return FText::FromString(FallbackEnglish);
	}

	FString ResolveCounterTip(const FOutpostDeathUiState& State, const FOutpostDeathUiConfig& Config, bool bGerman)
	{
		if (bGerman && !State.CounterTipOverrideDe.IsEmpty()) { return State.CounterTipOverrideDe; }
		if (!bGerman && !State.CounterTipOverrideEn.IsEmpty()) { return State.CounterTipOverrideEn; }

		const FString AttackerStr = State.KillingHit.AttackerTypeId.IsNone() ? FString() : State.KillingHit.AttackerTypeId.ToString();
		const FString AttackStr = State.KillingHit.AttackId.IsNone() ? FString() : State.KillingHit.AttackId.ToString();

		const FOutpostDeathCounterTipConfig* ExactMatch = nullptr;
		const FOutpostDeathCounterTipConfig* TypeMatch = nullptr;
		const FOutpostDeathCounterTipConfig* Fallback = nullptr;

		for (const FOutpostDeathCounterTipConfig& Tip : Config.CounterTips)
		{
			if (Tip.AttackerType.Equals(TEXT("default"), ESearchCase::IgnoreCase))
			{
				Fallback = &Tip;
				continue;
			}
			if (!AttackerStr.IsEmpty() && Tip.AttackerType.Equals(AttackerStr, ESearchCase::IgnoreCase))
			{
				if (!AttackStr.IsEmpty() && Tip.AttackId.Equals(AttackStr, ESearchCase::IgnoreCase))
				{
					ExactMatch = &Tip;
					break;
				}
				if (!TypeMatch)
				{
					TypeMatch = &Tip;
				}
			}
		}

		const FOutpostDeathCounterTipConfig* Chosen = ExactMatch ? ExactMatch : (TypeMatch ? TypeMatch : Fallback);
		if (!Chosen)
		{
			return bGerman
				? TEXT("Nutze Deckung und weiche schweren Angriffen rechtzeitig aus.")
				: TEXT("Use cover and dodge before heavy attacks land.");
		}
		return (bGerman && !Chosen->TipDe.IsEmpty()) ? Chosen->TipDe : Chosen->TipEn;
	}

	FString FormatDistanceMeters(float DistanceMeters)
	{
		const int32 Rounded = FMath::Max(0, FMath::RoundToInt(DistanceMeters));
		return FString::Printf(TEXT("%d m"), Rounded);
	}

	FString ResolveAttackerDisplayName(FName AttackerTypeId, const FString& FallbackEn, const FString& FallbackDe, bool bGerman)
	{
		const FString Id = AttackerTypeId.ToString();
		if (Id.Equals(TEXT("runner"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Läufer") : TEXT("Runner"); }
		if (Id.Equals(TEXT("runner_old"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Alter Läufer") : TEXT("Old Runner"); }
		if (Id.Equals(TEXT("spitter"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Spucker") : TEXT("Spitter"); }
		if (Id.Equals(TEXT("spitter_caustic"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Ätzspucker") : TEXT("Caustic Spitter"); }
		if (Id.Equals(TEXT("shepherd"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Hirte") : TEXT("Shepherd"); }
		if (Id.Equals(TEXT("shooter"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Schütze") : TEXT("Shooter"); }
		if (Id.Equals(TEXT("porter"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Der Porter") : TEXT("The Porter"); }
		if (Id.Equals(TEXT("broodmother"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Die Brutmutter") : TEXT("Brood Mother"); }
		if (Id.Equals(TEXT("brood_egg"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Eierhaufen") : TEXT("Brood Egg"); }
		if (bGerman && !FallbackDe.IsEmpty()) { return FallbackDe; }
		if (!bGerman && !FallbackEn.IsEmpty()) { return FallbackEn; }
		return !Id.IsEmpty() ? Id : (bGerman ? TEXT("Unbekannt") : TEXT("Unknown"));
	}

	FString ResolveAttackDisplayName(FName AttackId, const FString& FallbackEn, const FString& FallbackDe, bool bGerman)
	{
		const FString Id = AttackId.ToString();
		if (Id.Contains(TEXT("bite"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Biss") : TEXT("Bite"); }
		if (Id.Contains(TEXT("claw"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("slash"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Klaue") : TEXT("Claw"); }
		if (Id.Contains(TEXT("spit"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("acid"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Säurespucke") : TEXT("Acid Spit"); }
		if (Id.Contains(TEXT("shot"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("rifle"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("bolt"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Schuss") : TEXT("Shot"); }
		if (Id.Contains(TEXT("charge"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Ansturm") : TEXT("Charge"); }
		if (Id.Contains(TEXT("slam"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Bodenschlag") : TEXT("Ground Slam"); }
		if (Id.Contains(TEXT("scream"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Brutschrei") : TEXT("Brood Scream"); }
		if (Id.Contains(TEXT("puddle"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("pool"), ESearchCase::IgnoreCase)) { return bGerman ? TEXT("Säurelache") : TEXT("Acid Pool"); }
		if (bGerman && !FallbackDe.IsEmpty()) { return FallbackDe; }
		if (!bGerman && !FallbackEn.IsEmpty()) { return FallbackEn; }
		return !Id.IsEmpty() ? Id : (bGerman ? TEXT("Treffer") : TEXT("Strike"));
	}

	bool IsAmberFluidColorSafe(const FLinearColor& Color)
	{
		// Amber/gold has strong red AND substantial green (G >= 0.45 * R) and low blue; blood-red has G < 0.35 * R.
		return Color.R >= 0.6f && Color.G >= Color.R * 0.50f && Color.B <= Color.G * 0.70f;
	}
}

// ---------------------------------------------------------------------------
// SOutpostDeathUiWidget (pure Slate, 1080p/1440p/4K/21:9, mouse+kb+controller)
// ---------------------------------------------------------------------------

class SOutpostDeathUiWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostDeathUiWidget)
		: _Owner(nullptr)
	{}
		SLATE_ARGUMENT(UOutpostDeathUiSubsystem*, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPtr = InArgs._Owner;
		LoadFonts();
		SetVisibility(EVisibility::HitTestInvisible);
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(1920.0, 1080.0);
	}

	bool HandleKeyDown(const FKeyEvent& KeyEvent)
	{
		UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsAnyDeathUiActive())
		{
			return false;
		}
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance()); Menu && Menu->IsMenuOpen())
		{
			return false;
		}
		const FKey Key = KeyEvent.GetKey();
		const EOutpostDeathUiPhase Phase = Owner->GetPhase();
		const FOutpostDeathUiState& St = Owner->GetState();

		FKey UseKey = EKeys::E;
		if (const UOutpostSettings* Settings = UOutpostSettings::Get(Owner->GetGameInstance()))
		{
			const FKey K = Settings->GetPrimaryKeyForAction(EOutpostInputDevice::KeyboardMouse, TEXT("Use"));
			if (K.IsValid()) { UseKey = K; }
		}

		if (Phase == EOutpostDeathUiPhase::Downed)
		{
			if (KeyEvent.IsRepeat()) { return true; }
			if (!St.bWaitingAtBossEntrance && !St.bSquadWipedAtBoss
				&& (Key == UseKey || Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom))
			{
				Owner->RequestSendDrone();
				return true;
			}
			// Let Escape / Start pass to UOutpostMenuSubsystem to open Escape menu.
			if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
			{
				return false;
			}
			return true;
		}

		if (Phase == EOutpostDeathUiPhase::DroneFlight || Phase == EOutpostDeathUiPhase::SerumInject)
		{
			if (!KeyEvent.IsRepeat() && (Key == EKeys::T || Key == EKeys::Gamepad_FaceButton_Top))
			{
				Owner->RequestToggleAutopilot();
				return true;
			}
			if (St.bDroneInSerumRange && (Key == UseKey || Key == EKeys::Gamepad_FaceButton_Bottom))
			{
				Owner->SetSerumHoldInput(true);
				return true;
			}
		}
		return false;
	}

	bool HandleKeyUp(const FKeyEvent& KeyEvent)
	{
		UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || (Owner->GetPhase() != EOutpostDeathUiPhase::DroneFlight && Owner->GetPhase() != EOutpostDeathUiPhase::SerumInject))
		{
			return false;
		}
		FKey UseKey = EKeys::E;
		if (const UOutpostSettings* Settings = UOutpostSettings::Get(Owner->GetGameInstance()))
		{
			const FKey K = Settings->GetPrimaryKeyForAction(EOutpostInputDevice::KeyboardMouse, TEXT("Use"));
			if (K.IsValid()) { UseKey = K; }
		}
		const FKey Key = KeyEvent.GetKey();
		if (Key == UseKey || Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			Owner->SetSerumHoldInput(false);
		}
		return false;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		if (Owner->GetPhase() == EOutpostDeathUiPhase::Downed
			&& !Owner->GetState().bWaitingAtBossEntrance
			&& !Owner->GetState().bSquadWipedAtBoss
			&& CachedSendDroneRect.Contains(Pos))
		{
			Owner->RequestSendDrone();
			return FReply::Handled();
		}
		if (Owner->GetPhase() == EOutpostDeathUiPhase::DroneFlight || Owner->GetPhase() == EOutpostDeathUiPhase::SerumInject)
		{
			if (CachedAutopilotRect.Contains(Pos))
			{
				Owner->RequestToggleAutopilot();
				return FReply::Handled();
			}
			if (Owner->GetState().bDroneInSerumRange && CachedSerumBtnRect.Contains(Pos))
			{
				Owner->SetSerumHoldInput(true);
				return FReply::Handled();
			}
		}
		return FReply::Unhandled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get();
			Owner && (Owner->GetPhase() == EOutpostDeathUiPhase::DroneFlight || Owner->GetPhase() == EOutpostDeathUiPhase::SerumInject))
		{
			Owner->SetSerumHoldInput(false);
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
		const UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsAnyDeathUiActive() || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}
		const FOutpostDeathUiState& St = Owner->GetState();
		const FOutpostDeathUiConfig& Cfg = Owner->GetConfig();
		const FVector2f ViewSize(AllottedGeometry.GetLocalSize());
		if (ViewSize.X < 64.f || ViewSize.Y < 64.f)
		{
			return LayerId;
		}

		const float S = FMath::Min(ViewSize.X / FMath::Max(1.f, Cfg.ReferenceWidth), ViewSize.Y / FMath::Max(1.f, Cfg.ReferenceHeight));
		EnsureFonts(S);

		const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
		const FSlateResourceHandle WhiteHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);
		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
		const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance());
		const bool bPad = Menu && Menu->IsUsingGamepad();

		FString UseKeyLabel = bPad ? TEXT("A") : TEXT("E");
		if (!bPad)
		{
			if (const UOutpostSettings* Settings = UOutpostSettings::Get(Owner->GetGameInstance()))
			{
				FOutpostActionBinding B;
				if (Settings->FindBinding(EOutpostInputDevice::KeyboardMouse, TEXT("Use"), B) && B.IsBound())
				{
					UseKeyLabel = OutpostSettingsRules::FormatKeyLabel(B.PrimaryKey, false, Settings->GetData().ButtonLabels);
				}
			}
		}

		const FLinearColor Backdrop = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.Backdrop, FLinearColor(0.035f, 0.031f, 0.028f, 0.72f));
		const FLinearColor PanelBg = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.PanelBg, FLinearColor(0.062f, 0.057f, 0.052f, 0.94f));
		const FLinearColor Border = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.Border, FLinearColor(0.435f, 0.400f, 0.345f, 1.f));
		const FLinearColor Ink = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.Ink, FLinearColor(0.941f, 0.902f, 0.808f, 1.f));
		const FLinearColor InkBright = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.InkBright, FLinearColor(1.f, 0.965f, 0.863f, 1.f));
		const FLinearColor Dim = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.Dim, FLinearColor(0.710f, 0.667f, 0.569f, 1.f));
		const FLinearColor Amber = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.AmberSerum, FLinearColor(0.910f, 0.659f, 0.220f, 1.f));
		const FLinearColor AmberGlow = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.AmberGlow, FLinearColor(0.988f, 0.788f, 0.369f, 1.f));
		const FLinearColor AllySafe = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.AllySafe, FLinearColor(0.447f, 0.824f, 0.580f, 1.f));

		CachedSendDroneRect = {};
		CachedAutopilotRect = {};
		CachedSerumBtnRect = {};

		if (St.Phase == EOutpostDeathUiPhase::Downed)
		{
			return PaintDownedScreen(AllottedGeometry, Transform, OutDrawElements, LayerId, ViewSize, S, St, Cfg, bGerman, UseKeyLabel,
				Backdrop, PanelBg, Border, Ink, InkBright, Dim, Amber, AmberGlow, AllySafe, WhiteHandle);
		}
		if (St.Phase == EOutpostDeathUiPhase::DroneFlight || St.Phase == EOutpostDeathUiPhase::SerumInject)
		{
			return PaintDroneHud(AllottedGeometry, Transform, OutDrawElements, LayerId, ViewSize, S, St, bGerman, bPad, UseKeyLabel,
				PanelBg, Border, Ink, InkBright, Dim, Amber, AmberGlow, WhiteHandle);
		}
		if (St.Phase == EOutpostDeathUiPhase::RevivedProtection)
		{
			return PaintRevivedBanner(AllottedGeometry, Transform, OutDrawElements, LayerId, ViewSize, S, St, bGerman,
				PanelBg, Border, InkBright, Amber, AllySafe, WhiteHandle);
		}
		return LayerId;
	}

private:
	void LoadFonts()
	{
		const UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get();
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
			Info.OutlineSettings.OutlineColor = FLinearColor(0.03f, 0.025f, 0.02f, 0.85f);
			return Info;
		};
		FontHeading = MakeInfo(DisplayFont, 42.f);
		FontSub = MakeInfo(DisplayFont, 26.f);
		FontBody = MakeInfo(BodyFont, 20.f);
		FontSmall = MakeInfo(BodyFont, 16.f);
		FontKey = MakeInfo(BodyFont, 18.f);
	}

	static FColor ToVertCol(const FLinearColor& C, float AlphaMult = 1.f)
	{
		FLinearColor R = C;
		R.A = FMath::Clamp(C.A * AlphaMult, 0.f, 1.f);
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

	int32 PaintDownedScreen(
		const FGeometry& Geom, const FSlateRenderTransform& T, FSlateWindowElementList& Out, int32 LayerId,
		const FVector2f& View, float S, const FOutpostDeathUiState& St, const FOutpostDeathUiConfig& Cfg,
		bool bGerman, const FString& UseKeyLabel,
		const FLinearColor& Backdrop, const FLinearColor& PanelBg, const FLinearColor& Border,
		const FLinearColor& Ink, const FLinearColor& InkBright, const FLinearColor& Dim,
		const FLinearColor& Amber, const FLinearColor& AmberGlow, const FLinearColor& AllySafe,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const float SafeX = FMath::Max(64.f * S, (View.X - 1920.f * S) * 0.5f + 64.f * S);
		const float SafeR = View.X - SafeX;
		const float SafeB = View.Y - 64.f * S;

		// Left info card: killer, attack, counter tip, and up to 2 prior hits (strictly NO blood/red splashes)
		const float CardW = FMath::Min(680.f * S, (SafeR - SafeX) * 0.52f);
		const int32 ShownPriors = FMath::Min(2, St.PriorHits.Num());
		const float CardH = (260.f + ShownPriors * 34.f) * S;
		const FDeathRect Card{ SafeX, SafeB - CardH, CardW, CardH };

		// Right action cluster (rule from entscheidungen.md: choice on the RIGHT, key badge on the LEFT in front of it)
		const float ActionW = FMath::Min(460.f * S, (SafeR - SafeX) * 0.42f);
		const float ActionH = 86.f * S;
		const float ActionX = SafeR - ActionW;
		const float ActionY = SafeB - ActionH;

		Verts.Reset();
		Indices.Reset();
		// Soft warm-dark veil over the live downed camera (no red blood vignette)
		AppendRect(T, 0.f, 0.f, View.X, View.Y, Backdrop, 0.65f);

		// Left card frame
		AppendRect(T, Card.Left, Card.Top, Card.Width, Card.Height, PanelBg);
		AppendOutline(T, Card.Left, Card.Top, Card.Width, Card.Height, 2.f * S, Border);
		AppendRect(T, Card.Left, Card.Top, 4.f * S, Card.Height, Amber);

		// Right action / ally revive / boss wait block
		if (St.bAllyComingToRevive)
		{
			const float AllyH = 74.f * S;
			const float AllyY = ActionY - AllyH - 14.f * S;
			AppendRect(T, ActionX, AllyY, ActionW, AllyH, PanelBg);
			AppendOutline(T, ActionX, AllyY, ActionW, AllyH, 2.f * S, AllySafe);
			const float BarW = (ActionW - 32.f * S) * FMath::Clamp(St.AllyReviveProgress, 0.f, 1.f);
			AppendRect(T, ActionX + 16.f * S, AllyY + AllyH - 16.f * S, ActionW - 32.f * S, 6.f * S, FLinearColor(0.15f, 0.14f, 0.13f, 1.f));
			AppendRect(T, ActionX + 16.f * S, AllyY + AllyH - 16.f * S, BarW, 6.f * S, AllySafe);
		}

		if (St.bWaitingAtBossEntrance || St.bSquadWipedAtBoss)
		{
			AppendRect(T, ActionX, ActionY, ActionW, ActionH, PanelBg);
			AppendOutline(T, ActionX, ActionY, ActionW, ActionH, 2.f * S, Amber);
		}
		else
		{
			CachedSendDroneRect = { ActionX, ActionY, ActionW, ActionH };
			AppendRect(T, ActionX, ActionY, ActionW, ActionH, St.bAllyComingToRevive ? PanelBg : FLinearColor(0.13f, 0.11f, 0.085f, 0.96f));
			AppendOutline(T, ActionX, ActionY, ActionW, ActionH, 2.5f * S, St.bAllyComingToRevive ? Border : AmberGlow);
			// Key badge on the left of the button
			const float KeySz = 42.f * S;
			AppendRect(T, ActionX + 16.f * S, ActionY + (ActionH - KeySz) * 0.5f, KeySz, KeySz, Amber);
		}
		Flush(Out, LayerId++, WhiteHandle);

		// Left card text
		float Y = Card.Top + 18.f * S;
		const float X = Card.Left + 24.f * S;
		DrawText(Geom, Out, LayerId,
			OutpostDeathUiRules::GetLocalizedText(TEXT("DownedHeading"), TEXT("Downed")).ToString(),
			FontHeading, FVector2f(X, Y), 0.f, 0.f, InkBright);
		Y += 50.f * S;

		const FString KillerName = OutpostDeathUiRules::ResolveAttackerDisplayName(
			St.KillingHit.AttackerTypeId, St.KillingHit.AttackerNameEn, St.KillingHit.AttackerNameDe, bGerman);
		const FString AttackName = OutpostDeathUiRules::ResolveAttackDisplayName(
			St.KillingHit.AttackId, St.KillingHit.AttackNameEn, St.KillingHit.AttackNameDe, bGerman);
		const FString KilledByLine = FString::Printf(TEXT("%s: %s  —  %s (%.0f)"),
			*OutpostDeathUiRules::GetLocalizedText(TEXT("DownedByLabel"), TEXT("Taken down by")).ToString(),
			*KillerName,
			*AttackName,
			St.KillingHit.DamageAmount);
		DrawText(Geom, Out, LayerId, KilledByLine, FontSub, FVector2f(X, Y), 0.f, 0.f, AmberGlow);
		Y += 36.f * S;

		// Counter tip (1 clear sentence)
		const FString TipLabel = OutpostDeathUiRules::GetLocalizedText(TEXT("CounterTipHeading"), TEXT("What helps")).ToString();
		const FString TipBody = OutpostDeathUiRules::ResolveCounterTip(St, Cfg, bGerman);
		DrawText(Geom, Out, LayerId, FString::Printf(TEXT("%s: %s"), *TipLabel, *TipBody), FontBody, FVector2f(X, Y), 0.f, 0.f, Ink);
		Y += 36.f * S;

		// Up to 2 prior hits
		if (ShownPriors > 0)
		{
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("PriorHitsHeading"), TEXT("Previous hits")).ToString(),
				FontSmall, FVector2f(X, Y), 0.f, 0.f, Dim);
			Y += 24.f * S;
			for (int32 i = 0; i < ShownPriors; ++i)
			{
				const FOutpostDamageHitEntry& H = St.PriorHits[i];
				const FString HName = OutpostDeathUiRules::ResolveAttackerDisplayName(
					H.AttackerTypeId, H.AttackerNameEn, H.AttackerNameDe, bGerman);
				const FString HAtk = OutpostDeathUiRules::ResolveAttackDisplayName(
					H.AttackId, H.AttackNameEn, H.AttackNameDe, bGerman);
				const FString Line = FString::Printf(TEXT("• %s — %s (-%.0f, %.1fs)"),
					*HName, *HAtk, H.DamageAmount, H.SecondsBeforeDeath);
				DrawText(Geom, Out, LayerId, Line, FontSmall, FVector2f(X + 8.f * S, Y), 0.f, 0.f, Dim);
				Y += 28.f * S;
			}
		}

		// Nothing lost reassurance
		DrawText(Geom, Out, LayerId,
			OutpostDeathUiRules::GetLocalizedText(TEXT("NothingLost"), TEXT("Nothing lost — your gear stays with you.")).ToString(),
			FontSmall, FVector2f(X, Card.Bottom() - 26.f * S), 0.f, 0.f, Dim);

		// Right side text
		if (St.bAllyComingToRevive)
		{
			const float AllyH = 74.f * S;
			const float AllyY = ActionY - AllyH - 14.f * S;
			const FString AllyLine = FText::Format(
				OutpostDeathUiRules::GetLocalizedText(TEXT("AllyComing"), TEXT("{0} is coming to help you up")),
				FText::FromString(St.AllyName.IsEmpty() ? TEXT("Squad") : St.AllyName)).ToString();
			DrawText(Geom, Out, LayerId, AllyLine, FontBody, FVector2f(ActionX + 16.f * S, AllyY + 14.f * S), 0.f, 0.f, AllySafe);
		}

		if (St.bSquadWipedAtBoss)
		{
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("BossResetNotice"), TEXT("Everyone is down — the encounter resets, quest progress stays saved.")).ToString(),
				FontBody, FVector2f(ActionX + 18.f * S, ActionY + ActionH * 0.5f), 0.f, 0.5f, AmberGlow);
		}
		else if (St.bWaitingAtBossEntrance)
		{
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("BossDroneWaiting"), TEXT("Rescue drone waiting at the entrance")).ToString(),
				FontBody, FVector2f(ActionX + 18.f * S, ActionY + 18.f * S), 0.f, 0.f, AmberGlow);
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("BossSquadHint"), TEXT("Your squad can still pick you up during the fight.")).ToString(),
				FontSmall, FVector2f(ActionX + 18.f * S, ActionY + 48.f * S), 0.f, 0.f, Dim);
		}
		else
		{
			const float KeySz = 42.f * S;
			DrawText(Geom, Out, LayerId, UseKeyLabel, FontKey,
				FVector2f(ActionX + 16.f * S + KeySz * 0.5f, ActionY + ActionH * 0.5f), 0.5f, 0.5f, FLinearColor(0.05f, 0.04f, 0.03f, 1.f));
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("SendDrone"), TEXT("Send a rescue drone")).ToString(),
				FontSub, FVector2f(ActionX + 74.f * S, ActionY + 16.f * S), 0.f, 0.f, InkBright);
			const FString SafeName = (bGerman && !St.SafePointNameDe.IsEmpty()) ? St.SafePointNameDe : St.SafePointNameEn;
			const FString SubLine = FText::Format(
				OutpostDeathUiRules::GetLocalizedText(TEXT("SendDroneSub"), TEXT("From {0}, {1} m away")),
				FText::FromString(SafeName),
				FText::AsNumber(FMath::Max(0, FMath::RoundToInt(St.DistanceToBodyMeters)))).ToString();
			DrawText(Geom, Out, LayerId, SubLine, FontSmall, FVector2f(ActionX + 74.f * S, ActionY + 50.f * S), 0.f, 0.f, Dim);
		}
		return LayerId + 1;
	}

	int32 PaintDroneHud(
		const FGeometry& Geom, const FSlateRenderTransform& T, FSlateWindowElementList& Out, int32 LayerId,
		const FVector2f& View, float S, const FOutpostDeathUiState& St, bool bGerman, bool bPad, const FString& UseKeyLabel,
		const FLinearColor& PanelBg, const FLinearColor& Border, const FLinearColor& Ink, const FLinearColor& InkBright,
		const FLinearColor& Dim, const FLinearColor& Amber, const FLinearColor& AmberGlow,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const float SafeX = FMath::Max(64.f * S, (View.X - 1920.f * S) * 0.5f + 64.f * S);
		const float SafeR = View.X - SafeX;
		const float SafeB = View.Y - 64.f * S;

		Verts.Reset();
		Indices.Reset();

		// 1. Body distance marker in 3D projection space while still flying toward body
		const bool bInjecting = (St.Phase == EOutpostDeathUiPhase::SerumInject);
		if (!bInjecting && !St.bDroneInSerumRange)
		{
			const float Mx = FMath::Clamp(St.BodyScreenPosNorm.X * View.X, SafeX + 90.f * S, SafeR - 90.f * S);
			const float My = FMath::Clamp(St.BodyScreenPosNorm.Y * View.Y, 90.f * S, SafeB - 140.f * S);
			const float Mw = 156.f * S;
			const float Mh = 54.f * S;
			AppendRect(T, Mx - Mw * 0.5f, My - Mh, Mw, Mh, PanelBg, 0.92f);
			AppendOutline(T, Mx - Mw * 0.5f, My - Mh, Mw, Mh, 2.f * S, Amber);
			AppendRect(T, Mx - 2.f * S, My, 4.f * S, 18.f * S, AmberGlow);
		}

		// 2. Bottom flight-help bar (while flying) OR amber serum hold button on the right (when in range)
		if (bInjecting)
		{
			const float BarW = 420.f * S;
			const float BarH = 72.f * S;
			const float Bx = (View.X - BarW) * 0.5f;
			const float By = SafeB - BarH;
			AppendRect(T, Bx, By, BarW, BarH, PanelBg);
			AppendOutline(T, Bx, By, BarW, BarH, 2.f * S, AmberGlow);
			const float FillW = (BarW - 32.f * S) * FMath::Clamp(St.SerumInjectProgress, 0.f, 1.f);
			AppendRect(T, Bx + 16.f * S, By + BarH - 18.f * S, BarW - 32.f * S, 8.f * S, FLinearColor(0.14f, 0.12f, 0.10f, 1.f));
			AppendRect(T, Bx + 16.f * S, By + BarH - 18.f * S, FillW, 8.f * S, Amber);
		}
		else if (St.bDroneInSerumRange)
		{
			const float BtnW = 420.f * S;
			const float BtnH = 84.f * S;
			CachedSerumBtnRect = { SafeR - BtnW, SafeB - BtnH, BtnW, BtnH };
			AppendRect(T, CachedSerumBtnRect.Left, CachedSerumBtnRect.Top, BtnW, BtnH, PanelBg);
			AppendOutline(T, CachedSerumBtnRect.Left, CachedSerumBtnRect.Top, BtnW, BtnH, 2.5f * S, AmberGlow);
			// Amber fill behind hold bar
			const float FillW = (BtnW - 4.f * S) * FMath::Clamp(St.SerumHoldProgress, 0.f, 1.f);
			AppendRect(T, CachedSerumBtnRect.Left + 2.f * S, CachedSerumBtnRect.Bottom() - 10.f * S, FillW, 8.f * S, Amber);
			// Key badge on the left
			const float KeySz = 42.f * S;
			AppendRect(T, CachedSerumBtnRect.Left + 16.f * S, CachedSerumBtnRect.Top + (BtnH - KeySz) * 0.5f, KeySz, KeySz, Amber);
		}
		else
		{
			const float HelpW = 640.f * S;
			const float HelpH = 62.f * S;
			const float Hx = (View.X - HelpW) * 0.5f;
			const float Hy = SafeB - HelpH;
			AppendRect(T, Hx, Hy, HelpW, HelpH, PanelBg, 0.90f);
			AppendOutline(T, Hx, Hy, HelpW, HelpH, 1.5f * S, Border);

			// Clickable autopilot pill on right end of bar
			CachedAutopilotRect = { Hx + HelpW - 210.f * S, Hy + 8.f * S, 198.f * S, HelpH - 16.f * S };
			AppendRect(T, CachedAutopilotRect.Left, CachedAutopilotRect.Top, CachedAutopilotRect.Width, CachedAutopilotRect.Height,
				St.bAutopilotActive ? FLinearColor(0.24f, 0.18f, 0.08f, 1.f) : FLinearColor(0.11f, 0.10f, 0.09f, 1.f));
			AppendOutline(T, CachedAutopilotRect.Left, CachedAutopilotRect.Top, CachedAutopilotRect.Width, CachedAutopilotRect.Height,
				1.5f * S, St.bAutopilotActive ? AmberGlow : Border);
		}
		Flush(Out, LayerId++, WhiteHandle);

		// Texts
		if (!bInjecting && !St.bDroneInSerumRange)
		{
			const float Mx = FMath::Clamp(St.BodyScreenPosNorm.X * View.X, SafeX + 90.f * S, SafeR - 90.f * S);
			const float My = FMath::Clamp(St.BodyScreenPosNorm.Y * View.Y, 90.f * S, SafeB - 140.f * S);
			DrawText(Geom, Out, LayerId, OutpostDeathUiRules::FormatDistanceMeters(St.DistanceToBodyMeters),
				FontSub, FVector2f(Mx, My - 48.f * S), 0.5f, 0.f, AmberGlow);
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("BodyMarkerLabel"), TEXT("Your body")).ToString(),
				FontSmall, FVector2f(Mx, My - 22.f * S), 0.5f, 0.f, Ink);

			if (St.bLandingOffsetActive)
			{
				DrawText(Geom, Out, LayerId,
					OutpostDeathUiRules::GetLocalizedText(TEXT("LandingOffsetHint"), TEXT("Body blocked — landing clear nearby (up to 10 m)")).ToString(),
					FontSmall, FVector2f(View.X * 0.5f, SafeB - 86.f * S), 0.5f, 0.f, AmberGlow);
			}

			const float HelpW = 640.f * S;
			const float HelpH = 62.f * S;
			const float Hx = (View.X - HelpW) * 0.5f;
			const float Hy = SafeB - HelpH;
			const FString FlyLine = bPad
				? FString::Printf(TEXT("[RT] %s   [LS] %s"),
					*OutpostDeathUiRules::GetLocalizedText(TEXT("FlightControlsFly"), TEXT("Fly")).ToString(),
					*OutpostDeathUiRules::GetLocalizedText(TEXT("FlightControlsSteer"), TEXT("Steer")).ToString())
				: FString::Printf(TEXT("[W] %s   [A/D] %s   [Shift] %s"),
					*OutpostDeathUiRules::GetLocalizedText(TEXT("FlightControlsFly"), TEXT("Fly")).ToString(),
					*OutpostDeathUiRules::GetLocalizedText(TEXT("FlightControlsSteer"), TEXT("Steer")).ToString(),
					*OutpostDeathUiRules::GetLocalizedText(TEXT("FlightControlsBoost"), TEXT("Fast")).ToString());
			DrawText(Geom, Out, LayerId, FlyLine, FontBody, FVector2f(Hx + 20.f * S, Hy + HelpH * 0.5f), 0.f, 0.5f, Ink);

			const FString PilotKey = bPad ? TEXT("Y") : TEXT("T");
			const FString PilotTxt = FString::Printf(TEXT("[%s] %s"), *PilotKey,
				*OutpostDeathUiRules::GetLocalizedText(
					St.bAutopilotActive ? TEXT("AutopilotOn") : TEXT("FlightControlsAutopilot"),
					St.bAutopilotActive ? TEXT("Autopilot active") : TEXT("Autopilot")).ToString());
			DrawText(Geom, Out, LayerId, PilotTxt, FontSmall,
				FVector2f(CachedAutopilotRect.Left + CachedAutopilotRect.Width * 0.5f, CachedAutopilotRect.Top + CachedAutopilotRect.Height * 0.5f),
				0.5f, 0.5f, St.bAutopilotActive ? AmberGlow : InkBright);
		}
		else if (bInjecting)
		{
			const float BarW = 420.f * S;
			const float BarH = 72.f * S;
			const float By = SafeB - BarH;
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("SerumInjecting"), TEXT("Administering amber serum...")).ToString(),
				FontBody, FVector2f(View.X * 0.5f, By + 16.f * S), 0.5f, 0.f, AmberGlow);
		}
		else if (St.bDroneInSerumRange)
		{
			const float KeySz = 42.f * S;
			DrawText(Geom, Out, LayerId, UseKeyLabel, FontKey,
				FVector2f(CachedSerumBtnRect.Left + 16.f * S + KeySz * 0.5f, CachedSerumBtnRect.Top + CachedSerumBtnRect.Height * 0.5f),
				0.5f, 0.5f, FLinearColor(0.05f, 0.04f, 0.03f, 1.f));
			DrawText(Geom, Out, LayerId,
				OutpostDeathUiRules::GetLocalizedText(TEXT("HoldSerum"), TEXT("Hold to administer serum")).ToString(),
				FontBody, FVector2f(CachedSerumBtnRect.Left + 74.f * S, CachedSerumBtnRect.Top + CachedSerumBtnRect.Height * 0.5f),
				0.f, 0.5f, InkBright);
		}

		// One-time concise Serum onboarding strip during the player's first drone flight (toggleable, never blocks/pauses)
		if (const UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get())
		{
			if (!bInjecting && Owner->ShouldShowFirstSerumHint())
			{
				const FString HintLine = FText::Format(
					OutpostDeathUiRules::GetLocalizedText(TEXT("SerumFirstHint"), TEXT("Fly to your body and hold {0} to inject serum")),
					FText::FromString(UseKeyLabel)).ToString();
				const float StripW = FMath::Min(660.f * S, View.X - 120.f * S);
				const float StripH = 44.f * S;
				const float Sx = (View.X - StripW) * 0.5f;
				const float Sy = 44.f * S;
				Verts.Reset(); Indices.Reset();
				AppendRect(T, Sx, Sy, StripW, StripH, PanelBg, 0.90f);
				AppendRect(T, Sx, Sy, 4.f * S, StripH, AmberGlow);
				AppendOutline(T, Sx, Sy, StripW, StripH, 1.2f * S, Border);
				Flush(Out, LayerId++, WhiteHandle);
				DrawText(Geom, Out, LayerId, HintLine, FontSmall, FVector2f(View.X * 0.5f, Sy + StripH * 0.5f), 0.5f, 0.5f, InkBright);
			}
		}
		return LayerId + 1;
	}

	int32 PaintRevivedBanner(
		const FGeometry& Geom, const FSlateRenderTransform& T, FSlateWindowElementList& Out, int32 LayerId,
		const FVector2f& View, float S, const FOutpostDeathUiState& St, bool bGerman,
		const FLinearColor& PanelBg, const FLinearColor& Border, const FLinearColor& InkBright,
		const FLinearColor& Amber, const FLinearColor& AllySafe, const FSlateResourceHandle& WhiteHandle) const
	{
		const float W = 440.f * S;
		const float H = 74.f * S;
		const float X = (View.X - W) * 0.5f;
		const float Y = View.Y * 0.18f;

		Verts.Reset();
		Indices.Reset();
		AppendRect(T, X, Y, W, H, PanelBg, 0.92f);
		AppendOutline(T, X, Y, W, H, 2.f * S, AllySafe);
		Flush(Out, LayerId++, WhiteHandle);

		FString Title = OutpostDeathUiRules::GetLocalizedText(TEXT("BackOnFeet"), TEXT("Back on your feet")).ToString();
		if (!St.RevivedByAllyName.IsEmpty())
		{
			const FString Line = (bGerman && !St.RevivedByAllyLineDe.IsEmpty()) ? St.RevivedByAllyLineDe : St.RevivedByAllyLineEn;
			Title = Line.IsEmpty() ? St.RevivedByAllyName : FString::Printf(TEXT("%s: %s"), *St.RevivedByAllyName, *Line);
		}
		DrawText(Geom, Out, LayerId, Title, FontBody, FVector2f(View.X * 0.5f, Y + 14.f * S), 0.5f, 0.f, InkBright);

		const int32 Secs = FMath::Max(1, FMath::CeilToInt(St.ProtectionSecondsRemaining));
		const FString SafeLine = FText::Format(
			OutpostDeathUiRules::GetLocalizedText(TEXT("SafeForSeconds"), TEXT("Safe for {0}")),
			FText::AsNumber(Secs)).ToString();
		DrawText(Geom, Out, LayerId, SafeLine, FontSmall, FVector2f(View.X * 0.5f, Y + 44.f * S), 0.5f, 0.f, Amber);
		return LayerId + 1;
	}

	TWeakObjectPtr<UOutpostDeathUiSubsystem> OwnerPtr;
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;
	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);

	mutable float CachedScale = -1.f;
	mutable FSlateFontInfo FontHeading;
	mutable FSlateFontInfo FontSub;
	mutable FSlateFontInfo FontBody;
	mutable FSlateFontInfo FontSmall;
	mutable FSlateFontInfo FontKey;

	mutable FDeathRect CachedSendDroneRect;
	mutable FDeathRect CachedAutopilotRect;
	mutable FDeathRect CachedSerumBtnRect;
	mutable TArray<FSlateVertex> Verts;
	mutable TArray<SlateIndex> Indices;
};

// ---------------------------------------------------------------------------
// Input processor for I6b
// ---------------------------------------------------------------------------

class FOutpostDeathUiInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostDeathUiInputProcessor(UOutpostDeathUiSubsystem* InOwner) : OwnerPtr(InOwner) {}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		if (UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostDeathUiWidget>(W)->HandleKeyDown(InKeyEvent);
			}
		}
		return false;
	}
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		if (UOutpostDeathUiSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostDeathUiWidget>(W)->HandleKeyUp(InKeyEvent);
			}
		}
		return false;
	}

private:
	TWeakObjectPtr<UOutpostDeathUiSubsystem> OwnerPtr;
};

// ---------------------------------------------------------------------------
// UOutpostDeathUiSubsystem
// ---------------------------------------------------------------------------

UOutpostDeathUiSubsystem* UOutpostDeathUiSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	if (const UGameInstance* GI = Cast<UGameInstance>(WorldContext))
	{
		return GI->GetSubsystem<UOutpostDeathUiSubsystem>();
	}
	if (const UWorld* World = WorldContext->GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UOutpostDeathUiSubsystem>();
		}
	}
	return nullptr;
}

void UOutpostDeathUiSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Err;
	if (!OutpostDeathUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/death_ui.json"), Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost death ui: %s (using defaults)"), *Err);
	}
	OutpostDeathUiRules::RegisterLocalization(Config);

	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostDeathUiSubsystem::OnWorldBeginTearDown);
	if (FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FOutpostDeathUiInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 1);
	}
}

void UOutpostDeathUiSubsystem::Deinitialize()
{
	ClearState();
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

void UOutpostDeathUiSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		ClearState();
		RemoveWidget();
	}
}

bool UOutpostDeathUiSubsystem::IsTickable() const
{
	return !IsTemplate() && GetGameInstance() != nullptr;
}

TStatId UOutpostDeathUiSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostDeathUiSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostDeathUiSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

TSharedPtr<SWidget> UOutpostDeathUiSubsystem::GetFocusWidget() const
{
	return Widget;
}

void UOutpostDeathUiSubsystem::EnsureWidgetAttached()
{
	if (Widget.IsValid() || !FSlateApplication::IsInitialized()) { return; }
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	UGameViewportClient* VP = World->GetGameViewport();
	if (!VP) { return; }
	Widget = SNew(SOutpostDeathUiWidget).Owner(this);
	VP->AddViewportWidgetContent(Widget.ToSharedRef(), 32);
	AttachedViewport = VP;
}

void UOutpostDeathUiSubsystem::RemoveWidget()
{
	if (!Widget.IsValid()) { return; }
	if (UGameViewportClient* VP = AttachedViewport.Get())
	{
		VP->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	AttachedViewport.Reset();
	Widget.Reset();
}

void UOutpostDeathUiSubsystem::SyncFocusStack(EOutpostDeathUiPhase OldPhase, EOutpostDeathUiPhase NewPhase)
{
	const bool bWasModal = (OldPhase == EOutpostDeathUiPhase::Downed);
	const bool bNowModal = (NewPhase == EOutpostDeathUiPhase::Downed);
	if (bNowModal && !bWasModal)
	{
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
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
		{
			Menu->PushUiLayer(EOutpostUiLayer::DeathScreen);
		}
	}
	else if (!bNowModal && bWasModal)
	{
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
		{
			Menu->PopUiLayer(EOutpostUiLayer::DeathScreen);
		}
	}
}

void UOutpostDeathUiSubsystem::SetState(const FOutpostDeathUiState& NewState)
{
	const EOutpostDeathUiPhase OldPhase = State.Phase;
	State = NewState;
	// Never get stuck showing "Safe for 1" when revive protection has already elapsed (finding #8).
	if (State.Phase == EOutpostDeathUiPhase::RevivedProtection && State.ProtectionSecondsRemaining <= 0.01f)
	{
		State.Phase = EOutpostDeathUiPhase::None;
		State.ProtectionSecondsRemaining = 0.f;
	}
	if (State.PriorHits.Num() > 2)
	{
		State.PriorHits.SetNum(2);
	}
	if (State.Phase != EOutpostDeathUiPhase::None)
	{
		EnsureWidgetAttached();
		if (Widget.IsValid())
		{
			const bool bClickable = (State.Phase == EOutpostDeathUiPhase::Downed
				|| State.Phase == EOutpostDeathUiPhase::DroneFlight
				|| State.Phase == EOutpostDeathUiPhase::SerumInject);
			Widget->SetVisibility(bClickable ? EVisibility::Visible : EVisibility::HitTestInvisible);
		}
	}
	else if (Widget.IsValid())
	{
		Widget->SetVisibility(EVisibility::Collapsed);
	}
	const bool bAllowsSerumHold = (State.Phase == EOutpostDeathUiPhase::DroneFlight || State.Phase == EOutpostDeathUiPhase::SerumInject);
	if (!bAllowsSerumHold && bSerumHoldInputActive)
	{
		bSerumHoldInputActive = false;
		OnSerumHoldChanged.Broadcast(false);
	}
	SyncFocusStack(OldPhase, State.Phase);
}

void UOutpostDeathUiSubsystem::ClearState()
{
	FOutpostDeathUiState Empty;
	SetState(Empty);
}

void UOutpostDeathUiSubsystem::RequestSendDrone()
{
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	OnRequestSendDrone.Broadcast();
}

void UOutpostDeathUiSubsystem::RequestToggleAutopilot()
{
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	OnRequestToggleAutopilot.Broadcast();
}

void UOutpostDeathUiSubsystem::SetSerumHoldInput(bool bHeld)
{
	if (bSerumHoldInputActive == bHeld) { return; }
	bSerumHoldInputActive = bHeld;
	OnSerumHoldChanged.Broadcast(bHeld);
}

void UOutpostDeathUiSubsystem::Tick(float DeltaTime)
{
	if (State.Phase == EOutpostDeathUiPhase::DroneFlight)
	{
		if (UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance()))
		{
			if (Settings->AreControlHintsEnabled() && !Settings->HasSeenControlHint(TEXT("hint_serum")))
			{
				bShowingFirstSerumHint = true;
				FirstSerumHintElapsed += FMath::Max(0.f, DeltaTime);
				if (FirstSerumHintElapsed >= 7.0f)
				{
					bShowingFirstSerumHint = false;
					Settings->MarkControlHintSeen(TEXT("hint_serum"));
				}
			}
			else
			{
				bShowingFirstSerumHint = false;
			}
		}
	}
	else if (State.Phase == EOutpostDeathUiPhase::SerumInject)
	{
		if (bShowingFirstSerumHint)
		{
			bShowingFirstSerumHint = false;
			if (UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance()))
			{
				Settings->MarkControlHintSeen(TEXT("hint_serum"));
			}
		}
	}
	else
	{
		bShowingFirstSerumHint = false;
		FirstSerumHintElapsed = 0.f;
	}

	if (State.Phase == EOutpostDeathUiPhase::RevivedProtection)
	{
		State.ProtectionSecondsRemaining = FMath::Max(0.f, State.ProtectionSecondsRemaining - FMath::Max(0.f, DeltaTime));
		if (State.ProtectionSecondsRemaining <= 0.01f)
		{
			ClearState();
		}
	}
}
