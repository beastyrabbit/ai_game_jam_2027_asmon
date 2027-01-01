// The menu of the shooting range: settings and keys in one place, for the mouse. The real game has its own menu.

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "OutpostCharacter.h"
#include "OutpostGameMode.h"

namespace
{
	struct FChoice
	{
		const TCHAR* Text;
		int32 Value;
	};

	struct FRow
	{
		const TCHAR* Label;
		const TCHAR* Variable;
		TArray<FChoice> Choices;
	};

	const TCHAR* const SaveSection = TEXT("Outpost.TestMenu");
	const TCHAR* const MouseVariable = TEXT("outpost.MouseSpeed");

	const TArray<FRow>& Rows()
	{
		static const TArray<FRow> All = {
			{TEXT("Gegner"), TEXT("outpost.EnemiesFrozen"), {{TEXT("Greifen an"), 0}, {TEXT("Stehen still"), 1}}},
			{TEXT("Du bist"), TEXT("outpost.Invulnerable"), {{TEXT("Verwundbar"), 0}, {TEXT("Unverwundbar"), 1}}},
			{TEXT("Ansicht"), TEXT("outpost.View"), {{TEXT("Schulterblick"), 0}, {TEXT("Ich-Perspektive"), 1}}},
			{TEXT("Visier"), TEXT("outpost.Sight"), {{TEXT("Ohne"), 0}, {TEXT("Eisern"), 1}, {TEXT("Rotpunkt"), 2}, {TEXT("Fernrohr"), 3}}},
			{TEXT("Treffereffekte"), TEXT("outpost.HitEffects"), {{TEXT("Reduziert"), 0}, {TEXT("Voll"), 1}}},
			{TEXT("Kamerawackeln"), TEXT("outpost.CameraShake"), {{TEXT("Aus"), 0}, {TEXT("An"), 1}}},
			{TEXT("Bewegungsunschärfe"), TEXT("r.MotionBlurQuality"), {{TEXT("Aus"), 0}, {TEXT("An"), 4}}},
			{TEXT("V-Sync"), TEXT("r.VSync"), {{TEXT("Aus"), 0}, {TEXT("An"), 1}}},
		};
		return All;
	}

	const TCHAR* const MenuKeys[][2] = {
		{TEXT("W A S D"), TEXT("laufen")},
		{TEXT("Shift"), TEXT("rennen")},
		{TEXT("Leertaste"), TEXT("springen")},
		{TEXT("Strg"), TEXT("hocken")},
		{TEXT("Shift, dann Strg"), TEXT("rutschen")},
		{TEXT("Daumentaste, Alt"), TEXT("Ausweichrolle")},
		{TEXT("Linke Maustaste"), TEXT("schießen")},
		{TEXT("Rechte Maustaste"), TEXT("zielen")},
		{TEXT("R"), TEXT("nachladen")},
		{TEXT("Q, X, Mausrad"), TEXT("Waffe wechseln")},
		{TEXT("V"), TEXT("Ansicht wechseln")},
		{TEXT("T"), TEXT("Visier wechseln")},
	};

	const FLinearColor MenuInk(0.95f, 0.92f, 0.82f), MenuAmber(1.f, 0.62f, 0.12f), MenuDark(0.012f, 0.014f, 0.016f);

	void Store(const TCHAR* Name, float Value)
	{
		IConsoleManager::Get().FindConsoleVariable(Name)->Set(Value, ECVF_SetByConsole);
		GConfig->SetFloat(SaveSection, Name, Value, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void AOutpostHUD::BeginPlay()
{
	Super::BeginPlay();
	TArray<const TCHAR*> Names = {MouseVariable};
	for (const FRow& Row : Rows())
	{
		Names.Add(Row.Variable);
	}
	for (const TCHAR* Name : Names)
	{
		float Value = 0.f;
		if (GConfig->GetFloat(SaveSection, Name, Value, GGameUserSettingsIni))
		{
			IConsoleManager::Get().FindConsoleVariable(Name)->Set(Value, ECVF_SetByConsole);
		}
	}
}

void AOutpostHUD::OpenMenu(bool bOpen)
{
	bMenuOpen = bOpen;
	if (AOutpostCharacter* Player = Cast<AOutpostCharacter>(GetOwningPawn()))
	{
		Player->SetControlsOff(bOpen);
	}
	if (GetNetMode() == NM_Standalone)
	{
		PlayerOwner->SetPause(bOpen);
	}
	PlayerOwner->SetShowMouseCursor(bOpen);
	if (bOpen)
	{
		PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
	else
	{
		PlayerOwner->SetInputMode(FInputModeGameOnly());
	}
}

void AOutpostHUD::Write(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bCentre, bool bBold)
{
	const float S = Canvas->ClipY / 1080.f;
	FCanvasTextItem Item(FVector2D(X, Y) * S, FText::FromString(Text), FSlateFontInfo(GEngine->GetMediumFont(), Size * S, bBold ? TEXT("Bold") : TEXT("Regular")), Color);
	Item.bCentreX = Item.bCentreY = bCentre;
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.8f), FVector2D(1.5f * S, 1.5f * S));
	Canvas->DrawItem(Item);
}

bool AOutpostHUD::DrawButton(const FString& Text, float X, float Y, float W, float H, bool bActive)
{
	const float S = Canvas->ClipY / 1080.f;
	float MouseX = -1.f, MouseY = -1.f;
	PlayerOwner->GetMousePosition(MouseX, MouseY);
	const bool bOver = MouseX >= X * S && MouseX < (X + W) * S && MouseY >= Y * S && MouseY < (Y + H) * S;
	if (bOver)
	{
		DrawRect(MenuInk, (X - 2) * S, (Y - 2) * S, (W + 4) * S, (H + 4) * S);
	}
	DrawRect(bActive ? MenuAmber : bOver ? FLinearColor(0.10f, 0.11f, 0.12f) : FLinearColor(0.045f, 0.05f, 0.055f), X * S, Y * S, W * S, H * S);
	FCanvasTextItem Item(FVector2D(X + W / 2, Y + H / 2) * S, FText::FromString(Text), FSlateFontInfo(GEngine->GetMediumFont(), 17.f * S, bActive ? TEXT("Bold") : TEXT("Regular")), bActive ? MenuDark : MenuInk);
	Item.bCentreX = Item.bCentreY = true;
	Canvas->DrawItem(Item);
	return bOver && PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton);
}

void AOutpostHUD::DrawMenu()
{
	const float S = Canvas->ClipY / 1080.f;
	const float PanelW = 1500.f, PanelH = 880.f, Left = (Canvas->ClipX / S - PanelW) / 2, Top = (1080.f - PanelH) / 2;
	DrawRect(FLinearColor(0, 0, 0, 0.55f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	DrawRect(FLinearColor(MenuDark.R, MenuDark.G, MenuDark.B, 0.97f), Left * S, Top * S, PanelW * S, PanelH * S);

	const float Label = Left + 50, Field = Left + 320, FieldW = 600, RowH = 46, Step = 68;
	Write(TEXT("Einstellungen"), Label, Top + 34, 26, MenuAmber, false, true);
	float Y = Top + 110;
	for (const FRow& Row : Rows())
	{
		Write(Row.Label, Label, Y + 8, 18, MenuInk);
		const int32 Current = IConsoleManager::Get().FindConsoleVariable(Row.Variable)->GetInt();
		const float W = (FieldW - 8 * (Row.Choices.Num() - 1)) / Row.Choices.Num();
		for (int32 i = 0; i < Row.Choices.Num(); ++i)
		{
			if (DrawButton(Row.Choices[i].Text, Field + i * (W + 8), Y, W, RowH, Row.Choices[i].Value == Current))
			{
				Store(Row.Variable, Row.Choices[i].Value);
			}
		}
		Y += Step;
	}

	const float Speed = IConsoleManager::Get().FindConsoleVariable(MouseVariable)->GetFloat();
	Write(TEXT("Mausgeschwindigkeit"), Label, Y + 8, 18, MenuInk);
	if (DrawButton(TEXT("langsamer"), Field, Y, 200, RowH, false))
	{
		Store(MouseVariable, FMath::Max(0.1f, Speed - 0.1f));
	}
	Write(FString::Printf(TEXT("%.1f"), Speed), Field + 300, Y + RowH / 2, 20, MenuInk, true, true);
	if (DrawButton(TEXT("schneller"), Field + 400, Y, 200, RowH, false))
	{
		Store(MouseVariable, FMath::Min(4.f, Speed + 0.1f));
	}

	const float KeyX = Left + 1010;
	Write(TEXT("Tasten"), KeyX, Top + 34, 26, MenuAmber, false, true);
	Y = Top + 116;
	for (const TCHAR* const (&Key)[2] : MenuKeys)
	{
		Write(Key[0], KeyX, Y, 16, MenuInk, false, true);
		Write(Key[1], KeyX + 230, Y, 16, MenuInk);
		Y += 48;
	}

	if (DrawButton(TEXT("Weiterspielen (Esc)"), Label, Top + PanelH - 92, 420, 56, true))
	{
		OpenMenu(false);
	}
	if (DrawButton(TEXT("Spiel beenden"), Field + FieldW - 280, Top + PanelH - 92, 280, 56, false))
	{
		UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
	}
}
