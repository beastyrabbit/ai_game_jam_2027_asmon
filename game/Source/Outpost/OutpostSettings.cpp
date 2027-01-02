#include "OutpostSettings.h"

#include "OutpostQuality.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"

// Runtime CVars synchronized with UOutpostSettings so gameplay, HUD and audio systems can read them directly.
static TAutoConsoleVariable<FString> CVarOutpostHudVariant(
	TEXT("outpost.HudVariant"),
	TEXT("line"),
	TEXT("Combat HUD presentation variant: line or bar"));

static TAutoConsoleVariable<int32> CVarOutpostHudShownInCombat(
	TEXT("outpost.HudShownInCombat"),
	0,
	TEXT("0: essentials only in combat, 1: everything visible"));

static TAutoConsoleVariable<int32> CVarOutpostDamageNumbers(
	TEXT("outpost.DamageNumbers"),
	1,
	TEXT("0: all damage numbers, 1: critical only, 2: none"));

static TAutoConsoleVariable<int32> CVarOutpostStreamMode(
	TEXT("outpost.StreamMode"),
	0,
	TEXT("1: hides names and chat of other players for livestreaming"));

static TAutoConsoleVariable<float> CVarOutpostFov(
	TEXT("outpost.Fov"),
	90.f,
	TEXT("Player field of view in degrees (70..110)"));

static TAutoConsoleVariable<float> CVarOutpostVolumeMaster(
	TEXT("outpost.VolumeMaster"),
	0.8f,
	TEXT("Master volume multiplier (0..1)"));

static TAutoConsoleVariable<float> CVarOutpostVolumeSfx(
	TEXT("outpost.VolumeSfx"),
	0.9f,
	TEXT("Weapons and effects volume multiplier (0..1)"));

static TAutoConsoleVariable<float> CVarOutpostVolumeVoices(
	TEXT("outpost.VolumeVoices"),
	1.0f,
	TEXT("Voices volume multiplier (0..1)"));

static TAutoConsoleVariable<float> CVarOutpostVolumeMusic(
	TEXT("outpost.VolumeMusic"),
	0.7f,
	TEXT("Music volume multiplier (0..1)"));

static TAutoConsoleVariable<float> CVarOutpostVolumeUi(
	TEXT("outpost.VolumeUi"),
	0.6f,
	TEXT("Interface sound volume multiplier (0..1)"));

static TAutoConsoleVariable<FString> CVarOutpostVoiceLang(
	TEXT("outpost.VoiceLang"),
	TEXT("en"),
	TEXT("Voiceover language code: en or de"));

static TAutoConsoleVariable<int32> CVarOutpostSubtitles(
	TEXT("outpost.Subtitles"),
	1,
	TEXT("1: subtitles enabled, 0: disabled"));

static TAutoConsoleVariable<int32> CVarOutpostSubtitleSize(
	TEXT("outpost.SubtitleSize"),
	1,
	TEXT("Subtitle size: 0 small, 1 medium, 2 large"));

static TAutoConsoleVariable<float> CVarOutpostMouseSensitivity(
	TEXT("outpost.MouseSensitivity"),
	1.0f,
	TEXT("Mouse look sensitivity multiplier"));

static TAutoConsoleVariable<float> CVarOutpostMouseAimSensitivity(
	TEXT("outpost.MouseAimSensitivity"),
	0.78f,
	TEXT("Mouse look sensitivity multiplier while aiming"));

static TAutoConsoleVariable<int32> CVarOutpostInvertMouseY(
	TEXT("outpost.InvertMouseY"),
	0,
	TEXT("1: invert vertical mouse look"));

static TAutoConsoleVariable<float> CVarOutpostStickSensitivity(
	TEXT("outpost.StickSensitivity"),
	1.0f,
	TEXT("Controller stick look sensitivity multiplier"));

static TAutoConsoleVariable<float> CVarOutpostStickAimSensitivity(
	TEXT("outpost.StickAimSensitivity"),
	0.78f,
	TEXT("Controller stick look sensitivity multiplier while aiming"));

static TAutoConsoleVariable<int32> CVarOutpostAimAssist(
	TEXT("outpost.AimAssist"),
	1,
	TEXT("Controller aim assist: 0 off, 1 light, 2 medium"));

static TAutoConsoleVariable<int32> CVarOutpostVibration(
	TEXT("outpost.Vibration"),
	1,
	TEXT("1: controller rumble enabled, 0: disabled"));

static TAutoConsoleVariable<int32> CVarOutpostButtonLabels(
	TEXT("outpost.ButtonLabels"),
	0,
	TEXT("Controller glyph style: 0 automatic, 1 letters, 2 shapes"));

static TAutoConsoleVariable<int32> CVarOutpostReducedMotion(
	TEXT("outpost.ReducedMotion"),
	0,
	TEXT("1: fewer flashes and stops menu animations"));

static TAutoConsoleVariable<int32> CVarOutpostColorBlindMode(
	TEXT("outpost.ColorBlindMode"),
	0,
	TEXT("Color vision assistance: 0 standard, 1 red-green (deuteranope), 2 blue-yellow (tritanope)"));

static TAutoConsoleVariable<int32> CVarOutpostStrongTextOutlines(
	TEXT("outpost.StrongTextOutlines"),
	0,
	TEXT("1: stronger text outlines for readability"));

static TAutoConsoleVariable<int32> CVarOutpostHoldToSprint(
	TEXT("outpost.HoldToSprint"),
	1,
	TEXT("1: hold to sprint, 0: toggle sprint"));

namespace
{
	void SetCVarInt(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByGameSetting);
		}
	}

	void SetCVarFloat(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByGameSetting);
		}
	}

	void SetCVarString(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(*Value, ECVF_SetByGameSetting);
		}
	}
}

namespace OutpostSettingsRules
{
	float MouseSliderToScale(int32 SliderValue)
	{
		const int32 Clamped = FMath::Clamp(SliderValue, 1, 100);
		// Piecewise smooth mapping: 1 -> 0.1, 45 -> 1.0, 100 -> 4.0
		if (Clamped <= 45)
		{
			const float T = static_cast<float>(Clamped - 1) / 44.f;
			return FMath::Lerp(0.1f, 1.0f, T);
		}
		const float T = static_cast<float>(Clamped - 45) / 55.f;
		return FMath::Lerp(1.0f, 4.0f, T);
	}

	float BrightnessSliderToGamma(int32 SliderValue)
	{
		const float T = static_cast<float>(FMath::Clamp(SliderValue, 0, 100)) / 100.f;
		return FMath::Lerp(1.6f, 2.8f, T);
	}

	EWindowMode::Type ScreenModeIndexToWindowMode(int32 ScreenModeIndex)
	{
		switch (ScreenModeIndex)
		{
		case 1: return EWindowMode::Fullscreen;
		case 2: return EWindowMode::Windowed;
		default: return EWindowMode::WindowedFullscreen;
		}
	}

	int32 WindowModeToScreenModeIndex(EWindowMode::Type WindowMode)
	{
		switch (WindowMode)
		{
		case EWindowMode::Fullscreen: return 1;
		case EWindowMode::Windowed: return 2;
		default: return 0;
		}
	}

	FString ResolveInitialLanguage(const FString& SystemCultureName, const TArray<FString>& SupportedCodes)
	{
		if (SupportedCodes.IsEmpty())
		{
			return TEXT("en");
		}
		FString Normalized = SystemCultureName;
		Normalized.ReplaceInline(TEXT("_"), TEXT("-"));
		Normalized.TrimStartAndEndInline();

		// Exact match first (e.g. "de" or "zh-CN")
		for (const FString& Code : SupportedCodes)
		{
			if (Code.Equals(Normalized, ESearchCase::IgnoreCase))
			{
				return Code;
			}
		}
		// Primary language subtag match (e.g. "de-DE" -> "de")
		FString Prefix = Normalized;
		int32 DashIdx = INDEX_NONE;
		if (Normalized.FindChar(TEXT('-'), DashIdx) && DashIdx > 0)
		{
			Prefix = Normalized.Left(DashIdx);
		}
		for (const FString& Code : SupportedCodes)
		{
			if (Code.Equals(Prefix, ESearchCase::IgnoreCase))
			{
				return Code;
			}
		}
		for (const FString& Code : SupportedCodes)
		{
			if (Code.Equals(TEXT("en"), ESearchCase::IgnoreCase))
			{
				return Code;
			}
		}
		return SupportedCodes[0];
	}

	TArray<FOutpostActionBinding> BuildDefaultKeyBindings()
	{
		auto Make = [](const TCHAR* Id, const TCHAR* Label, const TCHAR* Key) -> FOutpostActionBinding
		{
			FOutpostActionBinding B;
			B.ActionId = Id;
			B.LabelKey = Label;
			B.PrimaryKey = Key;
			return B;
		};
		return {
			Make(TEXT("Fire"), TEXT("ActFire"), TEXT("LeftMouseButton")),
			Make(TEXT("Aim"), TEXT("ActAim"), TEXT("RightMouseButton")),
			Make(TEXT("MoveForward"), TEXT("ActForward"), TEXT("W")),
			Make(TEXT("MoveBack"), TEXT("ActBack"), TEXT("S")),
			Make(TEXT("MoveLeft"), TEXT("ActLeft"), TEXT("A")),
			Make(TEXT("MoveRight"), TEXT("ActRight"), TEXT("D")),
			Make(TEXT("Sprint"), TEXT("ActSprint"), TEXT("LeftShift")),
			Make(TEXT("Jump"), TEXT("ActJump"), TEXT("SpaceBar")),
			Make(TEXT("Dodge"), TEXT("ActDodge"), TEXT("LeftAlt")),
			Make(TEXT("Crouch"), TEXT("ActCrouch"), TEXT("LeftControl")),
			Make(TEXT("Prone"), TEXT("ActProne"), TEXT("Z")),
			Make(TEXT("Reload"), TEXT("ActReload"), TEXT("R")),
			Make(TEXT("SwapWeapons"), TEXT("ActSwapWeapons"), TEXT("Q")),
			Make(TEXT("Pistol"), TEXT("ActPistol"), TEXT("X")),
			Make(TEXT("Use"), TEXT("ActUse"), TEXT("E")),
			Make(TEXT("Goggles"), TEXT("ActGoggles"), TEXT("N")),
			Make(TEXT("Device"), TEXT("ActDevice"), TEXT("G")),
			Make(TEXT("ShowEverything"), TEXT("ActShowEverything"), TEXT("Tab")),
			Make(TEXT("Character"), TEXT("ActCharacter"), TEXT("C")),
			Make(TEXT("Bag"), TEXT("ActBag"), TEXT("B")),
			Make(TEXT("Inspect"), TEXT("ActInspect"), TEXT("F")),
			Make(TEXT("Quests"), TEXT("ActQuests"), TEXT("L")),
			Make(TEXT("Map"), TEXT("ActMap"), TEXT("M")),
			Make(TEXT("TogglePerspective"), TEXT("ActPerspective"), TEXT("V")),
			Make(TEXT("ToggleCameraShake"), TEXT("ActToggleCameraShake"), TEXT("F4")),
			Make(TEXT("PartyInvite"), TEXT("ActPartyInvite"), TEXT("P")),
			Make(TEXT("PartyAccept"), TEXT("ActPartyAccept"), TEXT("J")),
			Make(TEXT("PartyDecline"), TEXT("ActPartyDecline"), TEXT("K")),
			Make(TEXT("Ability1"), TEXT("ActAbility1"), TEXT("One")),
			Make(TEXT("Ability2"), TEXT("ActAbility2"), TEXT("Two")),
			Make(TEXT("Ability3"), TEXT("ActAbility3"), TEXT("Three")),
			Make(TEXT("Ability4"), TEXT("ActAbility4"), TEXT("Four")),
			Make(TEXT("Ability5"), TEXT("ActAbility5"), TEXT("Five")),
			Make(TEXT("Ability6"), TEXT("ActAbility6"), TEXT("Six")),
			Make(TEXT("Ability7"), TEXT("ActAbility7"), TEXT("Seven")),
			Make(TEXT("Ability8"), TEXT("ActAbility8"), TEXT("Eight")),
			Make(TEXT("Ability9"), TEXT("ActAbility9"), TEXT("Nine")),
		};
	}

	TArray<FOutpostActionBinding> BuildDefaultGamepadBindings()
	{
		auto Make = [](const TCHAR* Id, const TCHAR* Label, const TCHAR* Key, const TCHAR* Mod = TEXT("")) -> FOutpostActionBinding
		{
			FOutpostActionBinding B;
			B.ActionId = Id;
			B.LabelKey = Label;
			B.PrimaryKey = Key;
			B.ModifierKey = Mod;
			return B;
		};
		return {
			Make(TEXT("Fire"), TEXT("ActFire"), TEXT("Gamepad_RightTrigger")),
			Make(TEXT("Aim"), TEXT("ActAim"), TEXT("Gamepad_LeftTrigger")),
			Make(TEXT("Sprint"), TEXT("ActSprint"), TEXT("Gamepad_LeftThumbstick")),
			Make(TEXT("Crouch"), TEXT("ActCrouch"), TEXT("Gamepad_RightThumbstick")),
			Make(TEXT("ComboNext"), TEXT("ActComboNext"), TEXT("Gamepad_RightShoulder")),
			Make(TEXT("Dodge"), TEXT("ActDodge"), TEXT("Gamepad_FaceButton_Right")),
			Make(TEXT("Jump"), TEXT("ActJump"), TEXT("Gamepad_FaceButton_Bottom")),
			Make(TEXT("Reload"), TEXT("ActReloadHoldUse"), TEXT("Gamepad_FaceButton_Left")),
			Make(TEXT("SwapWeapons"), TEXT("ActSwapWeapons"), TEXT("Gamepad_FaceButton_Top")),
			Make(TEXT("Pistol"), TEXT("ActPistol"), TEXT("Gamepad_DPad_Left")),
			Make(TEXT("Ability4"), TEXT("ActAbility4"), TEXT("Gamepad_FaceButton_Left"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("Ability5"), TEXT("ActAbility5"), TEXT("Gamepad_FaceButton_Bottom"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("Ability6"), TEXT("ActAbility6"), TEXT("Gamepad_FaceButton_Right"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("Ability7"), TEXT("ActAbility7"), TEXT("Gamepad_FaceButton_Top"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("Ability8"), TEXT("ActAbility8"), TEXT("Gamepad_RightShoulder"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("Ability9"), TEXT("ActAbility9"), TEXT("Gamepad_RightThumbstick"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("Goggles"), TEXT("ActGogglesHoldAll"), TEXT("Gamepad_DPad_Up")),
			Make(TEXT("Device"), TEXT("ActDevice"), TEXT("Gamepad_DPad_Down")),
			Make(TEXT("Bag"), TEXT("ActBag"), TEXT("Gamepad_DPad_Right")),
			Make(TEXT("Map"), TEXT("ActMapHoldQuests"), TEXT("Gamepad_Special_Left")),
			Make(TEXT("PartyInvite"), TEXT("ActPartyInvite"), TEXT("Gamepad_DPad_Up"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("PartyAccept"), TEXT("ActPartyAccept"), TEXT("Gamepad_DPad_Right"), TEXT("Gamepad_LeftShoulder")),
			Make(TEXT("PartyDecline"), TEXT("ActPartyDecline"), TEXT("Gamepad_DPad_Left"), TEXT("Gamepad_LeftShoulder")),
		};
	}

	FOutpostBindingConflict RebindActionInList(
		TArray<FOutpostActionBinding>& Bindings,
		int32 BindingIndex,
		const FString& NewPrimaryKey,
		const FString& NewModifierKey)
	{
		FOutpostBindingConflict Result;
		if (!Bindings.IsValidIndex(BindingIndex))
		{
			return Result;
		}

		FOutpostActionBinding Candidate = Bindings[BindingIndex];
		Candidate.PrimaryKey = NewPrimaryKey;
		Candidate.ModifierKey = NewPrimaryKey.IsEmpty() ? FString() : NewModifierKey;

		if (Candidate.IsBound())
		{
			for (int32 i = 0; i < Bindings.Num(); ++i)
			{
				if (i != BindingIndex && Bindings[i].MatchesChord(Candidate))
				{
					Result.bHadConflict = true;
					Result.ConflictingIndex = i;
					Result.ConflictingActionId = Bindings[i].ActionId;
					Result.ConflictingLabelKey = Bindings[i].LabelKey;
					Bindings[i].PrimaryKey.Empty();
					Bindings[i].ModifierKey.Empty();
					break;
				}
			}
		}

		Bindings[BindingIndex].PrimaryKey = Candidate.PrimaryKey;
		Bindings[BindingIndex].ModifierKey = Candidate.ModifierKey;
		return Result;
	}

	TArray<int32> FindDuplicateBindingIndices(const TArray<FOutpostActionBinding>& Bindings)
	{
		TArray<int32> Duplicates;
		for (int32 i = 0; i < Bindings.Num(); ++i)
		{
			if (!Bindings[i].IsBound())
			{
				continue;
			}
			for (int32 j = 0; j < Bindings.Num(); ++j)
			{
				if (i != j && Bindings[i].MatchesChord(Bindings[j]))
				{
					Duplicates.Add(i);
					break;
				}
			}
		}
		return Duplicates;
	}

	FString FormatKeyLabel(const FString& KeyName, bool bGamepad, EOutpostButtonLabelStyle Style)
	{
		if (KeyName.IsEmpty())
		{
			return FString();
		}
		if (bGamepad)
		{
			const bool bShapes = (Style == EOutpostButtonLabelStyle::Shapes);
			if (KeyName == TEXT("Gamepad_FaceButton_Bottom")) return bShapes ? TEXT("Cross") : TEXT("A");
			if (KeyName == TEXT("Gamepad_FaceButton_Right"))  return bShapes ? TEXT("Circle") : TEXT("B");
			if (KeyName == TEXT("Gamepad_FaceButton_Left"))   return bShapes ? TEXT("Square") : TEXT("X");
			if (KeyName == TEXT("Gamepad_FaceButton_Top"))    return bShapes ? TEXT("Triangle") : TEXT("Y");
			if (KeyName == TEXT("Gamepad_LeftShoulder"))      return bShapes ? TEXT("L1") : TEXT("LB");
			if (KeyName == TEXT("Gamepad_RightShoulder"))     return bShapes ? TEXT("R1") : TEXT("RB");
			if (KeyName == TEXT("Gamepad_LeftTrigger") || KeyName == TEXT("Gamepad_LeftTriggerAxis"))   return bShapes ? TEXT("L2") : TEXT("LT");
			if (KeyName == TEXT("Gamepad_RightTrigger") || KeyName == TEXT("Gamepad_RightTriggerAxis")) return bShapes ? TEXT("R2") : TEXT("RT");
			if (KeyName == TEXT("Gamepad_LeftThumbstick"))    return TEXT("L3");
			if (KeyName == TEXT("Gamepad_RightThumbstick"))   return TEXT("R3");
			if (KeyName == TEXT("Gamepad_DPad_Up"))           return TEXT("Up");
			if (KeyName == TEXT("Gamepad_DPad_Down"))         return TEXT("Down");
			if (KeyName == TEXT("Gamepad_DPad_Left"))         return TEXT("Left");
			if (KeyName == TEXT("Gamepad_DPad_Right"))        return TEXT("Right");
			if (KeyName == TEXT("Gamepad_Special_Left"))      return bShapes ? TEXT("Share") : TEXT("View");
			if (KeyName == TEXT("Gamepad_Special_Right"))     return bShapes ? TEXT("Options") : TEXT("Menu");
		}
		else
		{
			if (KeyName == TEXT("LeftMouseButton"))   return TEXT("LMB");
			if (KeyName == TEXT("RightMouseButton"))  return TEXT("RMB");
			if (KeyName == TEXT("MiddleMouseButton")) return TEXT("MMB");
			if (KeyName == TEXT("ThumbMouseButton"))  return TEXT("Mouse 4");
			if (KeyName == TEXT("ThumbMouseButton2")) return TEXT("Mouse 5");
			if (KeyName == TEXT("MouseScrollUp"))     return TEXT("Wheel Up");
			if (KeyName == TEXT("MouseScrollDown"))   return TEXT("Wheel Down");
			if (KeyName == TEXT("SpaceBar"))          return TEXT("Space");
			if (KeyName == TEXT("LeftShift"))         return TEXT("L-Shift");
			if (KeyName == TEXT("RightShift"))        return TEXT("R-Shift");
			if (KeyName == TEXT("LeftControl"))       return TEXT("L-Ctrl");
			if (KeyName == TEXT("RightControl"))      return TEXT("R-Ctrl");
			if (KeyName == TEXT("LeftAlt"))           return TEXT("L-Alt");
			if (KeyName == TEXT("RightAlt"))          return TEXT("R-Alt");
			if (KeyName == TEXT("One"))   return TEXT("1");
			if (KeyName == TEXT("Two"))   return TEXT("2");
			if (KeyName == TEXT("Three")) return TEXT("3");
			if (KeyName == TEXT("Four"))  return TEXT("4");
			if (KeyName == TEXT("Five"))  return TEXT("5");
			if (KeyName == TEXT("Six"))   return TEXT("6");
			if (KeyName == TEXT("Seven")) return TEXT("7");
			if (KeyName == TEXT("Eight")) return TEXT("8");
			if (KeyName == TEXT("Nine"))  return TEXT("9");
			if (KeyName == TEXT("Zero"))  return TEXT("0");
		}
		const FKey Key{FName(*KeyName)};
		return Key.IsValid() ? Key.GetDisplayName(false).ToString() : KeyName;
	}

	FString FormatActionBindingLabel(const FOutpostActionBinding& Binding, bool bGamepad, EOutpostButtonLabelStyle Style)
	{
		if (!Binding.IsBound())
		{
			return FString();
		}
		const FString Prim = FormatKeyLabel(Binding.PrimaryKey, bGamepad, Style);
		if (Binding.ModifierKey.IsEmpty())
		{
			return Prim;
		}
		const FString Mod = FormatKeyLabel(Binding.ModifierKey, bGamepad, Style);
		return Mod.IsEmpty() ? Prim : FString::Printf(TEXT("%s + %s"), *Mod, *Prim);
	}

	void Sanitize(FOutpostSettingsData& Data)
	{
		Data.ScreenMode = FMath::Clamp(Data.ScreenMode, 0, 2);
		Data.ResolutionX = FMath::Clamp(Data.ResolutionX, 640, 7680);
		Data.ResolutionY = FMath::Clamp(Data.ResolutionY, 480, 4320);
		Data.QualityLevel = FMath::Clamp(Data.QualityLevel, 0, 3);
		if (Data.FrameRateLimit != 0 && Data.FrameRateLimit != 30 && Data.FrameRateLimit != 60
			&& Data.FrameRateLimit != 120 && Data.FrameRateLimit != 144)
		{
			Data.FrameRateLimit = FMath::Clamp(Data.FrameRateLimit, 0, 360);
		}
		Data.FieldOfView = FMath::Clamp(Data.FieldOfView, 70, 110);
		Data.Brightness = FMath::Clamp(Data.Brightness, 0, 100);

		Data.MasterVolume = FMath::Clamp(Data.MasterVolume, 0, 100);
		Data.SfxVolume = FMath::Clamp(Data.SfxVolume, 0, 100);
		Data.VoicesVolume = FMath::Clamp(Data.VoicesVolume, 0, 100);
		Data.MusicVolume = FMath::Clamp(Data.MusicVolume, 0, 100);
		Data.UiVolume = FMath::Clamp(Data.UiVolume, 0, 100);

		if (Data.TextLanguage.IsEmpty())
		{
			Data.TextLanguage = TEXT("en");
		}
		if (!Data.VoiceLanguage.Equals(TEXT("de"), ESearchCase::IgnoreCase))
		{
			Data.VoiceLanguage = TEXT("en");
		}

		Data.MouseSensitivity = FMath::Clamp(Data.MouseSensitivity, 1, 100);
		Data.MouseAimSensitivity = FMath::Clamp(Data.MouseAimSensitivity, 1, 100);
		Data.StickSensitivity = FMath::Clamp(Data.StickSensitivity, 1, 100);
		Data.StickAimSensitivity = FMath::Clamp(Data.StickAimSensitivity, 1, 100);

		if (!Data.HudVariant.Equals(TEXT("bar"), ESearchCase::IgnoreCase))
		{
			Data.HudVariant = TEXT("line");
		}
		if (!Data.HudAmmoMode.Equals(TEXT("number"), ESearchCase::IgnoreCase)
			&& !Data.HudAmmoMode.Equals(TEXT("bars"), ESearchCase::IgnoreCase))
		{
			Data.HudAmmoMode = TEXT("both");
		}
		Data.InterfaceSizePercent = FMath::Clamp(Data.InterfaceSizePercent, 75, 150);

		Data.CameraShake = FMath::Clamp(Data.CameraShake, 0, 100);
		Data.LastNonZeroCameraShake = FMath::Clamp(Data.LastNonZeroCameraShake, 5, 100);
		if (Data.CameraShake > 0)
		{
			Data.LastNonZeroCameraShake = Data.CameraShake;
		}
	}

	void EnsureRequiredBindings(TArray<FOutpostActionBinding>& Bindings, const TArray<FOutpostActionBinding>& Defaults)
	{
		for (const FOutpostActionBinding& Def : Defaults)
		{
			const bool bExists = Bindings.ContainsByPredicate([&Def](const FOutpostActionBinding& Existing)
			{
				return Existing.ActionId.Equals(Def.ActionId, ESearchCase::IgnoreCase);
			});
			if (!bExists)
			{
				FOutpostActionBinding Added = Def;
				// Existing user bindings take precedence: if the new default chord collides, add the action unbound so UI highlights it.
				const bool bCollides = Added.IsBound() && Bindings.ContainsByPredicate([&Added](const FOutpostActionBinding& Existing)
				{
					return Existing.MatchesChord(Added);
				});
				if (bCollides)
				{
					Added.PrimaryKey.Empty();
					Added.ModifierKey.Empty();
				}
				Bindings.Add(MoveTemp(Added));
			}
		}
	}

	void ResetTab(
		FOutpostSettingsData& Data,
		EOutpostSettingsTab Tab,
		const TArray<FOutpostActionBinding>& DefaultKeyBindings,
		const TArray<FOutpostActionBinding>& DefaultGamepadBindings)
	{
		const FOutpostSettingsData Defaults;
		switch (Tab)
		{
		case EOutpostSettingsTab::Display:
			Data.ScreenMode = Defaults.ScreenMode;
			Data.ResolutionX = Defaults.ResolutionX;
			Data.ResolutionY = Defaults.ResolutionY;
			Data.QualityLevel = Defaults.QualityLevel;
			Data.FrameRateLimit = Defaults.FrameRateLimit;
			Data.bVSync = Defaults.bVSync;
			Data.FieldOfView = Defaults.FieldOfView;
			Data.Brightness = Defaults.Brightness;
			Data.bMotionBlur = Defaults.bMotionBlur;
			Data.bAutoResolutionScale = Defaults.bAutoResolutionScale;
			break;
		case EOutpostSettingsTab::Sound:
			Data.MasterVolume = Defaults.MasterVolume;
			Data.SfxVolume = Defaults.SfxVolume;
			Data.VoicesVolume = Defaults.VoicesVolume;
			Data.MusicVolume = Defaults.MusicVolume;
			Data.UiVolume = Defaults.UiVolume;
			Data.bMuteInBackground = Defaults.bMuteInBackground;
			break;
		case EOutpostSettingsTab::Language:
			Data.TextLanguage = Defaults.TextLanguage;
			Data.VoiceLanguage = Defaults.VoiceLanguage;
			Data.bSubtitles = Defaults.bSubtitles;
			Data.SubtitleSize = Defaults.SubtitleSize;
			Data.bHasSavedLanguage = true;
			break;
		case EOutpostSettingsTab::Controls:
		{
			const EOutpostInputDevice KeepDevice = Data.ActiveDevice;
			Data.MouseSensitivity = Defaults.MouseSensitivity;
			Data.MouseAimSensitivity = Defaults.MouseAimSensitivity;
			Data.bInvertMouseY = Defaults.bInvertMouseY;
			Data.StickSensitivity = Defaults.StickSensitivity;
			Data.StickAimSensitivity = Defaults.StickAimSensitivity;
			Data.AimAssist = Defaults.AimAssist;
			Data.bVibration = Defaults.bVibration;
			Data.ButtonLabels = Defaults.ButtonLabels;
			Data.KeyBindings = DefaultKeyBindings.IsEmpty() ? BuildDefaultKeyBindings() : DefaultKeyBindings;
			Data.GamepadBindings = DefaultGamepadBindings.IsEmpty() ? BuildDefaultGamepadBindings() : DefaultGamepadBindings;
			Data.ActiveDevice = KeepDevice;
			break;
		}
		case EOutpostSettingsTab::Interface:
			Data.HudVariant = Defaults.HudVariant;
			Data.HudAmmoMode = Defaults.HudAmmoMode;
			Data.HudCombatVisibility = Defaults.HudCombatVisibility;
			Data.DamageNumbers = Defaults.DamageNumbers;
			Data.InterfaceSizePercent = Defaults.InterfaceSizePercent;
			Data.bStreamMode = Defaults.bStreamMode;
			Data.bShowControlHints = Defaults.bShowControlHints;
			Data.bDeclinePartyInvites = Defaults.bDeclinePartyInvites;
			Data.SeenControlHintIds.Reset();
			break;
		case EOutpostSettingsTab::Comfort:
			Data.CameraShake = Defaults.CameraShake;
			Data.LastNonZeroCameraShake = Defaults.LastNonZeroCameraShake;
			Data.bFewerFlashes = Defaults.bFewerFlashes;
			Data.bReducedHitEffects = Defaults.bReducedHitEffects;
			Data.ColorBlindMode = Defaults.ColorBlindMode;
			Data.bStrongTextOutlines = Defaults.bStrongTextOutlines;
			Data.bHoldToSprint = Defaults.bHoldToSprint;
			break;
		default:
			break;
		}
		Sanitize(Data);
	}

	bool SaveDataToFile(const FOutpostSettingsData& Data, const FString& FilePath, FString* OutError)
	{
		FString JsonText;
		if (!FJsonObjectConverter::UStructToJsonObjectString(Data, JsonText, 0, 0, 0, nullptr, true))
		{
			if (OutError)
			{
				*OutError = TEXT("Failed to serialize FOutpostSettingsData to JSON");
			}
			return false;
		}
		const FString Dir = FPaths::GetPath(FilePath);
		if (!Dir.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*Dir, true);
		}
		if (!FFileHelper::SaveStringToFile(JsonText, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Failed to write settings file '%s'"), *FilePath);
			}
			return false;
		}
		return true;
	}

	bool LoadDataFromFile(const FString& FilePath, FOutpostSettingsData& OutData, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Cannot read settings file '%s'"), *FilePath);
			}
			return false;
		}
		FOutpostSettingsData Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, false, &Reason))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Invalid settings JSON '%s': %s"), *FilePath, *Reason.ToString());
			}
			return false;
		}
		Sanitize(Parsed);
		OutData = MoveTemp(Parsed);
		return true;
	}

	FString GetDefaultSettingsFilePath()
	{
		return FPaths::ProjectSavedDir() / TEXT("Config/OutpostSettings.json");
	}
}

UOutpostSettings* UOutpostSettings::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostSettings>() : nullptr;
}

void UOutpostSettings::SetStorageFileOverrideForTests(const FString& InFilePath)
{
	TestStorageFileOverride = InFilePath;
}

FString UOutpostSettings::ResolveSettingsFilePath() const
{
	return TestStorageFileOverride.IsEmpty() ? OutpostSettingsRules::GetDefaultSettingsFilePath() : TestStorageFileOverride;
}

void UOutpostSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	DefaultKeyBindings = OutpostSettingsRules::BuildDefaultKeyBindings();
	DefaultGamepadBindings = OutpostSettingsRules::BuildDefaultGamepadBindings();

	FString LoadError;
	bLoadedFromDisk = OutpostSettingsRules::LoadDataFromFile(ResolveSettingsFilePath(), Data, &LoadError);
	if (!bLoadedFromDisk)
	{
		Data.KeyBindings = DefaultKeyBindings;
		Data.GamepadBindings = DefaultGamepadBindings;
		// First launch: pick OS language when supported, otherwise English.
		const FString SystemCulture = FInternationalization::Get().GetDefaultLanguage()->GetName();
		Data.TextLanguage = OutpostSettingsRules::ResolveInitialLanguage(SystemCulture, SupportedLanguageCodes);
		Data.VoiceLanguage = Data.TextLanguage.Equals(TEXT("de"), ESearchCase::IgnoreCase) ? TEXT("de") : TEXT("en");
	}
	else
	{
		OutpostSettingsRules::EnsureRequiredBindings(Data.KeyBindings, DefaultKeyBindings);
		OutpostSettingsRules::EnsureRequiredBindings(Data.GamepadBindings, DefaultGamepadBindings);
	}

	SyncFromGameUserSettings();
	OutpostSettingsRules::Sanitize(Data);
	ConfirmedScreenMode = Data.ScreenMode;
	ConfirmedResolutionX = Data.ResolutionX;
	ConfirmedResolutionY = Data.ResolutionY;
	ApplyDisplayToGameUserSettings(false, false);
	ApplyRuntimeSettings();
}

void UOutpostSettings::Deinitialize()
{
	if (bPendingVideoModeConfirm)
	{
		RevertPendingVideoMode();
	}
	OnSettingsChanged.Clear();
	OnBindingsChanged.Clear();
	Super::Deinitialize();
}

void UOutpostSettings::ConfigureDefaults(
	const TArray<FOutpostActionBinding>& InDefaultKeyBindings,
	const TArray<FOutpostActionBinding>& InDefaultGamepadBindings,
	const TArray<FString>& InSupportedLanguageCodes)
{
	if (!InDefaultKeyBindings.IsEmpty())
	{
		DefaultKeyBindings = InDefaultKeyBindings;
	}
	if (!InDefaultGamepadBindings.IsEmpty())
	{
		DefaultGamepadBindings = InDefaultGamepadBindings;
	}
	if (!InSupportedLanguageCodes.IsEmpty())
	{
		SupportedLanguageCodes = InSupportedLanguageCodes;
	}

	if (!bLoadedFromDisk)
	{
		Data.KeyBindings = DefaultKeyBindings;
		Data.GamepadBindings = DefaultGamepadBindings;
		if (!Data.bHasSavedLanguage)
		{
			const FString SystemCulture = FInternationalization::Get().GetDefaultLanguage()->GetName();
			Data.TextLanguage = OutpostSettingsRules::ResolveInitialLanguage(SystemCulture, SupportedLanguageCodes);
			Data.VoiceLanguage = Data.TextLanguage.Equals(TEXT("de"), ESearchCase::IgnoreCase) ? TEXT("de") : TEXT("en");
		}
	}
	else
	{
		OutpostSettingsRules::EnsureRequiredBindings(Data.KeyBindings, DefaultKeyBindings);
		OutpostSettingsRules::EnsureRequiredBindings(Data.GamepadBindings, DefaultGamepadBindings);
	}
	OutpostSettingsRules::Sanitize(Data);
	ApplyRuntimeSettings();
	OnBindingsChanged.Broadcast();
}

void UOutpostSettings::SyncFromGameUserSettings()
{
	if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
	{
		UserSettings->LoadSettings(false);
		const FIntPoint Res = UserSettings->GetScreenResolution();
		if (Res.X >= 640 && Res.Y >= 480)
		{
			Data.ResolutionX = Res.X;
			Data.ResolutionY = Res.Y;
		}
		Data.ScreenMode = OutpostSettingsRules::WindowModeToScreenModeIndex(UserSettings->GetFullscreenMode());
		Data.bVSync = UserSettings->IsVSyncEnabled();
		Data.FrameRateLimit = FMath::Max(0, FMath::RoundToInt(UserSettings->GetFrameRateLimit()));
		const int32 Scalability = UserSettings->GetOverallScalabilityLevel();
		if (Scalability >= 0 && Scalability <= 3)
		{
			Data.QualityLevel = Scalability;
		}
	}
}

void UOutpostSettings::SaveConfirmedDataToDisk() const
{
	// Never persist an unconfirmed screen mode / resolution while the 15 s confirmation dialog is pending.
	FOutpostSettingsData ToSave = Data;
	if (bPendingVideoModeConfirm)
	{
		ToSave.ScreenMode = ConfirmedScreenMode;
		ToSave.ResolutionX = ConfirmedResolutionX;
		ToSave.ResolutionY = ConfirmedResolutionY;
	}
	FString SaveErr;
	if (!OutpostSettingsRules::SaveDataToFile(ToSave, ResolveSettingsFilePath(), &SaveErr))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost settings: %s"), *SaveErr);
	}
}

void UOutpostSettings::ApplyAndSave(bool bApplyVideoMode)
{
	OutpostSettingsRules::Sanitize(Data);
	Data.bHasSavedLanguage = true;

	if (!bPendingVideoModeConfirm)
	{
		ConfirmedScreenMode = Data.ScreenMode;
		ConfirmedResolutionX = Data.ResolutionX;
		ConfirmedResolutionY = Data.ResolutionY;
	}

	ApplyDisplayToGameUserSettings(bApplyVideoMode, !bPendingVideoModeConfirm);
	ApplyRuntimeSettings();
	SaveConfirmedDataToDisk();
	OnSettingsChanged.Broadcast();
}

void UOutpostSettings::ApplyBenchmarkChosenQuality(int32 ChosenTier)
{
	Data.QualityLevel = FMath::Clamp(ChosenTier, 0, 3);
	Data.bHasRunHardwareBenchmark = true;
	bApplyingBenchmarkQuality = true;
	ApplyAndSave(false);
	bApplyingBenchmarkQuality = false;
}

void UOutpostSettings::ApplyVideoModeForConfirmation(int32 NewScreenMode, int32 NewResolutionX, int32 NewResolutionY)
{
	if (!bPendingVideoModeConfirm)
	{
		ConfirmedScreenMode = Data.ScreenMode;
		ConfirmedResolutionX = Data.ResolutionX;
		ConfirmedResolutionY = Data.ResolutionY;
	}

	Data.ScreenMode = FMath::Clamp(NewScreenMode, 0, 2);
	Data.ResolutionX = FMath::Clamp(NewResolutionX, 640, 7680);
	Data.ResolutionY = FMath::Clamp(NewResolutionY, 480, 4320);

	// If the player returned to the already-confirmed mode/resolution, cancel the pending prompt cleanly.
	if (Data.ScreenMode == ConfirmedScreenMode
		&& Data.ResolutionX == ConfirmedResolutionX
		&& Data.ResolutionY == ConfirmedResolutionY)
	{
		bPendingVideoModeConfirm = false;
		PendingVideoConfirmRemainingSec = 0.f;
		ApplyDisplayToGameUserSettings(true, true);
		OnSettingsChanged.Broadcast();
		return;
	}

	bPendingVideoModeConfirm = true;
	PendingVideoConfirmRemainingSec = 15.f;
	// Apply resolution/fullscreen mode provisionally WITHOUT ConfirmVideoMode() and WITHOUT saving to disk.
	ApplyDisplayToGameUserSettings(true, false);
	OnSettingsChanged.Broadcast();
}

void UOutpostSettings::ConfirmPendingVideoMode()
{
	if (!bPendingVideoModeConfirm)
	{
		return;
	}
	bPendingVideoModeConfirm = false;
	PendingVideoConfirmRemainingSec = 0.f;
	ConfirmedScreenMode = Data.ScreenMode;
	ConfirmedResolutionX = Data.ResolutionX;
	ConfirmedResolutionY = Data.ResolutionY;

	if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
	{
		UserSettings->ConfirmVideoMode();
		UserSettings->SaveSettings();
	}
	SaveConfirmedDataToDisk();
	OnSettingsChanged.Broadcast();
}

void UOutpostSettings::RevertPendingVideoMode()
{
	if (!bPendingVideoModeConfirm)
	{
		return;
	}
	bPendingVideoModeConfirm = false;
	PendingVideoConfirmRemainingSec = 0.f;
	Data.ScreenMode = ConfirmedScreenMode;
	Data.ResolutionX = ConfirmedResolutionX;
	Data.ResolutionY = ConfirmedResolutionY;

	if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
	{
		UserSettings->RevertVideoMode();
		UserSettings->SetFullscreenMode(OutpostSettingsRules::ScreenModeIndexToWindowMode(ConfirmedScreenMode));
		UserSettings->SetScreenResolution(FIntPoint(ConfirmedResolutionX, ConfirmedResolutionY));
		if (!IsRunningCommandlet())
		{
			UserSettings->ApplyResolutionSettings(false);
		}
	}
	OnSettingsChanged.Broadcast();
}

bool UOutpostSettings::TickPendingVideoModeConfirm(float DeltaSeconds)
{
	if (!bPendingVideoModeConfirm)
	{
		return false;
	}
	PendingVideoConfirmRemainingSec -= FMath::Max(0.f, DeltaSeconds);
	if (PendingVideoConfirmRemainingSec <= 0.f)
	{
		RevertPendingVideoMode();
		return true;
	}
	return false;
}

void UOutpostSettings::ReapplyPostQualityUserOverrides()
{
	// Apply with ECVF_SetByCode so UE's scalability presets (BaseScalability.ini PostProcessQuality)
	// never overwrite the player's explicit Motion Blur, Brightness or FOV choice!
	if (IConsoleVariable* MbVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
	{
		MbVar->Set(Data.bMotionBlur ? 4 : 0, ECVF_SetByCode);
	}
	SetCVarFloat(TEXT("r.TonemapperGamma"), OutpostSettingsRules::BrightnessSliderToGamma(Data.Brightness));
	SetCVarFloat(TEXT("outpost.Fov"), static_cast<float>(Data.FieldOfView));
	if (UGameInstance* GI = GetGameInstance())
	{
		if (APlayerController* PC = GI->GetFirstLocalPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				if (UCameraComponent* Cam = Pawn->FindComponentByClass<UCameraComponent>())
				{
					Cam->SetFieldOfView(static_cast<float>(Data.FieldOfView));
				}
			}
		}
	}
}

void UOutpostSettings::ReapplyColorVisionDeficiency()
{
	SetCVarInt(TEXT("outpost.ColorBlindMode"), static_cast<int32>(Data.ColorBlindMode));
	if (FSlateApplication::IsInitialized())
	{
		if (FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer())
		{
			EColorVisionDeficiency Type = EColorVisionDeficiency::NormalVision;
			int32 Severity = 0;
			if (Data.ColorBlindMode == EOutpostColorBlindMode::RedGreen)
			{
				Type = EColorVisionDeficiency::Deuteranope;
				Severity = 7;
			}
			else if (Data.ColorBlindMode == EOutpostColorBlindMode::BlueYellow)
			{
				Type = EColorVisionDeficiency::Tritanope;
				Severity = 7;
			}
			Renderer->SetColorVisionDeficiencyType(Type, Severity, Severity > 0, false);
		}
	}
}

void UOutpostSettings::ApplyRuntimeSettings()
{
	OutpostSettingsRules::Sanitize(Data);

	ReapplyPostQualityUserOverrides();
	ApplySoundSettings();
	ApplyLanguageSettings();
	ApplyControlsSettings();
	ApplyInterfaceSettings();
	ApplyComfortSettings();
}

void UOutpostSettings::ApplyDisplayToGameUserSettings(bool bApplyVideoMode, bool bConfirmAndSaveVideoMode)
{
	const bool bQualityChanged = !bHasAppliedQualityOnce || (Data.QualityLevel != LastAppliedQualityLevel);
	const bool bAutoScaleChanged = !bHasAppliedQualityOnce || (Data.bAutoResolutionScale != bLastAppliedAutoScale);

	// Finding #12: Record explicit player quality choice so the first-launch benchmark can never overwrite it.
	if (bQualityChanged && bHasAppliedQualityOnce && !bApplyingBenchmarkQuality)
	{
		Data.bHasUserChosenQuality = true;
		Data.bHasRunHardwareBenchmark = true;
	}

	UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings();
	if (UserSettings)
	{
		UserSettings->SetFullscreenMode(OutpostSettingsRules::ScreenModeIndexToWindowMode(Data.ScreenMode));
		UserSettings->SetScreenResolution(FIntPoint(Data.ResolutionX, Data.ResolutionY));
		if (bQualityChanged)
		{
			UserSettings->SetOverallScalabilityLevel(Data.QualityLevel);
		}
		UserSettings->SetVSyncEnabled(Data.bVSync);
		UserSettings->SetFrameRateLimit(static_cast<float>(Data.FrameRateLimit));

		if (bApplyVideoMode && !IsRunningCommandlet())
		{
			UserSettings->ApplyNonResolutionSettings();
			UserSettings->ApplyResolutionSettings(false);
			if (bConfirmAndSaveVideoMode)
			{
				UserSettings->ConfirmVideoMode();
				UserSettings->SaveSettings();
			}
		}
		else
		{
			UserSettings->ApplyNonResolutionSettings();
			if (bConfirmAndSaveVideoMode)
			{
				UserSettings->SaveSettings();
			}
		}
	}

	// Finding #13: Only push quality tier / auto-scale changes when QualityLevel or bAutoResolutionScale actually changed,
	// so editing unrelated settings (such as volume, subtitles, language or controls) never resets dynamic resolution protection!
	if (UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(GetGameInstance()))
	{
		if (bAutoScaleChanged)
		{
			Quality->SetAutoScaleEnabled(Data.bAutoResolutionScale);
		}
		if (bQualityChanged)
		{
			if (bHasAppliedQualityOnce && !bApplyingBenchmarkQuality)
			{
				Quality->MarkUserChosenQuality();
			}
			Quality->ApplyQualityTier(Data.QualityLevel, true);
		}
	}

	LastAppliedQualityLevel = Data.QualityLevel;
	bLastAppliedAutoScale = Data.bAutoResolutionScale;
	bHasAppliedQualityOnce = true;
}

void UOutpostSettings::ApplySoundSettings()
{
	const float Master = static_cast<float>(Data.MasterVolume) / 100.f;
	FApp::SetVolumeMultiplier(Master);
	FApp::SetUnfocusedVolumeMultiplier(Data.bMuteInBackground ? 0.f : 1.f);

	if (GEngine)
	{
		FAudioDeviceHandle AudioHandle = GEngine->GetMainAudioDevice();
		if (AudioHandle.IsValid())
		{
			AudioHandle->SetTransientPrimaryVolume(Master);
		}
	}

	SetCVarFloat(TEXT("outpost.VolumeMaster"), Master);
	SetCVarFloat(TEXT("outpost.VolumeSfx"), static_cast<float>(Data.SfxVolume) / 100.f);
	SetCVarFloat(TEXT("outpost.VolumeVoices"), static_cast<float>(Data.VoicesVolume) / 100.f);
	SetCVarFloat(TEXT("outpost.VolumeMusic"), static_cast<float>(Data.MusicVolume) / 100.f);
	SetCVarFloat(TEXT("outpost.VolumeUi"), static_cast<float>(Data.UiVolume) / 100.f);
}

void UOutpostSettings::ApplyLanguageSettings()
{
	if (!Data.TextLanguage.IsEmpty())
	{
		FInternationalization::Get().SetCurrentCulture(Data.TextLanguage);
#if WITH_EDITOR && ENABLE_LOC_TESTING
		if (GIsEditor)
		{
			FTextLocalizationManager::Get().EnableGameLocalizationPreview(Data.TextLanguage);
		}
#endif
		FTextLocalizationManager::Get().WaitForAsyncTasks();
		// Synchronizes existing combat HUD localization (OutpostHud.cpp CVarHudLang).
		SetCVarString(TEXT("outpost.HudLang"), Data.TextLanguage);
	}
	SetCVarString(TEXT("outpost.VoiceLang"), Data.VoiceLanguage);
	SetCVarInt(TEXT("outpost.Subtitles"), Data.bSubtitles ? 1 : 0);
	SetCVarInt(TEXT("outpost.SubtitleSize"), static_cast<int32>(Data.SubtitleSize));
}

void UOutpostSettings::ApplyControlsSettings()
{
	SetCVarFloat(TEXT("outpost.MouseSensitivity"), OutpostSettingsRules::MouseSliderToScale(Data.MouseSensitivity));
	SetCVarFloat(TEXT("outpost.MouseAimSensitivity"), OutpostSettingsRules::MouseSliderToScale(Data.MouseAimSensitivity));
	SetCVarInt(TEXT("outpost.InvertMouseY"), Data.bInvertMouseY ? 1 : 0);
	SetCVarFloat(TEXT("outpost.StickSensitivity"), OutpostSettingsRules::MouseSliderToScale(Data.StickSensitivity));
	SetCVarFloat(TEXT("outpost.StickAimSensitivity"), OutpostSettingsRules::MouseSliderToScale(Data.StickAimSensitivity));
	SetCVarInt(TEXT("outpost.AimAssist"), static_cast<int32>(Data.AimAssist));
	SetCVarInt(TEXT("outpost.Vibration"), Data.bVibration ? 1 : 0);
	SetCVarInt(TEXT("outpost.ButtonLabels"), static_cast<int32>(Data.ButtonLabels));

	if (UGameInstance* GI = GetGameInstance())
	{
		if (APlayerController* PC = GI->GetFirstLocalPlayerController())
		{
			PC->bForceFeedbackEnabled = Data.bVibration;
		}
	}
}

void UOutpostSettings::ApplyInterfaceSettings()
{
	// Couples directly to existing OutpostHud CVars (outpost.HudScale, outpost.HudAmmoMode) plus outpost.HudVariant.
	SetCVarString(TEXT("outpost.HudVariant"), Data.HudVariant);
	SetCVarString(TEXT("outpost.HudAmmoMode"), Data.HudAmmoMode);
	SetCVarFloat(TEXT("outpost.HudScale"), static_cast<float>(Data.InterfaceSizePercent));
	SetCVarInt(TEXT("outpost.HudShownInCombat"), static_cast<int32>(Data.HudCombatVisibility));
	SetCVarInt(TEXT("outpost.DamageNumbers"), static_cast<int32>(Data.DamageNumbers));
	SetCVarInt(TEXT("outpost.StreamMode"), Data.bStreamMode ? 1 : 0);
}

void UOutpostSettings::ApplyComfortSettings()
{
	// outpost.CameraShake is registered by OutpostCharacter.cpp; write directly via ECVF_SetByCode
	// so menu slider & F4 toggle take effect immediately on landing dip and shot jolt.
	if (IConsoleVariable* ShakeVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.CameraShake")))
	{
		ShakeVar->Set(static_cast<float>(Data.CameraShake) / 100.f, ECVF_SetByCode);
	}
	SetCVarInt(TEXT("outpost.ReducedMotion"), Data.bFewerFlashes ? 1 : 0);
	// Couples directly to existing OutpostShapes CVar (outpost.HitEffects).
	SetCVarInt(TEXT("outpost.HitEffects"), Data.bReducedHitEffects ? 0 : 1);
	SetCVarInt(TEXT("outpost.StrongTextOutlines"), Data.bStrongTextOutlines ? 1 : 0);
	SetCVarInt(TEXT("outpost.HoldToSprint"), Data.bHoldToSprint ? 1 : 0);

	ReapplyColorVisionDeficiency();
}

FOutpostBindingConflict UOutpostSettings::RebindAction(
	EOutpostInputDevice Device,
	int32 BindingIndex,
	const FString& NewPrimaryKey,
	const FString& NewModifierKey)
{
	TArray<FOutpostActionBinding>& List = (Device == EOutpostInputDevice::Controller) ? Data.GamepadBindings : Data.KeyBindings;
	const FOutpostBindingConflict Conflict = OutpostSettingsRules::RebindActionInList(List, BindingIndex, NewPrimaryKey, NewModifierKey);
	ApplyAndSave(false);
	OnBindingsChanged.Broadcast();
	return Conflict;
}

void UOutpostSettings::ClearActionBinding(EOutpostInputDevice Device, int32 BindingIndex)
{
	TArray<FOutpostActionBinding>& List = (Device == EOutpostInputDevice::Controller) ? Data.GamepadBindings : Data.KeyBindings;
	if (List.IsValidIndex(BindingIndex))
	{
		List[BindingIndex].PrimaryKey.Empty();
		List[BindingIndex].ModifierKey.Empty();
		ApplyAndSave(false);
		OnBindingsChanged.Broadcast();
	}
}

void UOutpostSettings::ResetTabToDefaults(EOutpostSettingsTab Tab)
{
	const int32 PrevMode = Data.ScreenMode;
	const int32 PrevResX = Data.ResolutionX;
	const int32 PrevResY = Data.ResolutionY;

	OutpostSettingsRules::ResetTab(Data, Tab, DefaultKeyBindings, DefaultGamepadBindings);

	if (Tab == EOutpostSettingsTab::Display
		&& (Data.ScreenMode != PrevMode || Data.ResolutionX != PrevResX || Data.ResolutionY != PrevResY))
	{
		const int32 TargetMode = Data.ScreenMode;
		const int32 TargetResX = Data.ResolutionX;
		const int32 TargetResY = Data.ResolutionY;
		// Keep previous confirmed values until the player confirms the display reset within 15 seconds.
		Data.ScreenMode = PrevMode;
		Data.ResolutionX = PrevResX;
		Data.ResolutionY = PrevResY;
		ApplyRuntimeSettings();
		ApplyVideoModeForConfirmation(TargetMode, TargetResX, TargetResY);
		SaveConfirmedDataToDisk();
		return;
	}

	ApplyAndSave(false);
	if (Tab == EOutpostSettingsTab::Controls)
	{
		OnBindingsChanged.Broadcast();
	}
}

bool UOutpostSettings::FindBinding(EOutpostInputDevice Device, const FString& ActionId, FOutpostActionBinding& OutBinding) const
{
	const TArray<FOutpostActionBinding>& List = (Device == EOutpostInputDevice::Controller) ? Data.GamepadBindings : Data.KeyBindings;
	for (const FOutpostActionBinding& Entry : List)
	{
		if (Entry.ActionId.Equals(ActionId, ESearchCase::IgnoreCase))
		{
			OutBinding = Entry;
			return true;
		}
	}
	return false;
}

FKey UOutpostSettings::GetPrimaryKeyForAction(EOutpostInputDevice Device, const FString& ActionId) const
{
	FOutpostActionBinding Found;
	return FindBinding(Device, ActionId, Found) ? Found.GetPrimaryFKey() : EKeys::Invalid;
}

FKey UOutpostSettings::GetModifierKeyForAction(EOutpostInputDevice Device, const FString& ActionId) const
{
	FOutpostActionBinding Found;
	return FindBinding(Device, ActionId, Found) ? Found.GetModifierFKey() : EKeys::Invalid;
}

TArray<FOutpostActionBinding> UOutpostSettings::GetBindingsForAction(const FString& ActionId) const
{
	TArray<FOutpostActionBinding> Result;
	FOutpostActionBinding Found;
	if (FindBinding(EOutpostInputDevice::KeyboardMouse, ActionId, Found) && Found.IsBound())
	{
		Result.Add(Found);
	}
	if (FindBinding(EOutpostInputDevice::Controller, ActionId, Found) && Found.IsBound())
	{
		Result.Add(Found);
	}
	return Result;
}

bool UOutpostSettings::IsActionMatchingKey(const FString& ActionId, const FKey& Key, const FKey& HeldModifier) const
{
	if (!Key.IsValid())
	{
		return false;
	}
	FOutpostActionBinding Found;
	if (FindBinding(EOutpostInputDevice::KeyboardMouse, ActionId, Found) && Found.MatchesKeys(Key, HeldModifier))
	{
		return true;
	}
	if (FindBinding(EOutpostInputDevice::Controller, ActionId, Found) && Found.MatchesKeys(Key, HeldModifier))
	{
		return true;
	}
	return false;
}

bool UOutpostSettings::IsActionPressed(const APlayerController* PC, const FString& ActionId) const
{
	if (!PC)
	{
		return false;
	}
	auto CheckDevice = [this, PC, &ActionId](EOutpostInputDevice Dev) -> bool
	{
		FOutpostActionBinding Found;
		if (!FindBinding(Dev, ActionId, Found) || !Found.IsBound())
		{
			return false;
		}
		const FKey Primary = Found.GetPrimaryFKey();
		if (!Primary.IsValid() || !PC->IsInputKeyDown(Primary))
		{
			return false;
		}
		const FKey Modifier = Found.GetModifierFKey();
		return !Modifier.IsValid() || PC->IsInputKeyDown(Modifier);
	};
	return CheckDevice(EOutpostInputDevice::KeyboardMouse) || CheckDevice(EOutpostInputDevice::Controller);
}

bool UOutpostSettings::HasSeenControlHint(const FString& HintId) const
{
	return !HintId.IsEmpty() && Data.SeenControlHintIds.Contains(HintId);
}

void UOutpostSettings::MarkControlHintSeen(const FString& HintId)
{
	if (HintId.IsEmpty() || Data.SeenControlHintIds.Contains(HintId))
	{
		return;
	}
	Data.SeenControlHintIds.Add(HintId);
	SaveConfirmedDataToDisk();
}

void UOutpostSettings::ToggleCameraShakeEnabled()
{
	if (Data.CameraShake > 0)
	{
		Data.LastNonZeroCameraShake = Data.CameraShake;
		Data.CameraShake = 0;
	}
	else
	{
		Data.CameraShake = FMath::Clamp(Data.LastNonZeroCameraShake, 5, 100);
	}
	ApplyAndSave(false);
}

void UOutpostSettings::SyncCameraShakeFromCVar()
{
	IConsoleVariable* ShakeVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.CameraShake"));
	if (!ShakeVar)
	{
		return;
	}
	const int32 CVarPct = FMath::Clamp(FMath::RoundToInt(ShakeVar->GetFloat() * 100.f), 0, 100);
	if (CVarPct != Data.CameraShake)
	{
		if (CVarPct > 0)
		{
			Data.LastNonZeroCameraShake = CVarPct;
		}
		Data.CameraShake = CVarPct;
	}
}
