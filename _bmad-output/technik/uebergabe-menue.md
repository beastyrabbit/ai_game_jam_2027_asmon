# Übergabe Auftrag I3: Hauptmenü, Escape-Menü, Einstellungen und Mitwirkende

**Status:** geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC; bereit für Kompilierung und `Automation RunTests Outpost.Menu` durch die Programmierung).
**Branch:** `jam/menue`

## Neue und aktualisierte Dateien

- `game/Source/Outpost/OutpostSettings.h`, `game/Source/Outpost/OutpostSettings.cpp` — `UOutpostSettings` (`UGameInstanceSubsystem`), sofortige Anwendung und Persistenz (`UGameUserSettings` + `Saved/Config/OutpostSettings.json`), Display/Qualität/Auflösung/V-Sync/FPS-Limit, Audio-Lautstärken + Stummschalten im Hintergrund, Sprache + Systemerkennung beim Erststart, Maus-/Controller-Einstellungen, Tasten- und Controller-Chord-Umbelegung mit Konflikterkennung, direkte Kopplung an bestehende HUD-/Effekt-CVars (`outpost.HudScale`, `outpost.HudAmmoMode`, `outpost.HudLang`, `outpost.HitEffects`) und Farbsehschwäche-Filter (`SetColorVisionDeficiencyType`).
- `game/Source/Outpost/OutpostMenu.h`, `game/Source/Outpost/OutpostMenu.cpp` — `UOutpostMenuSubsystem`, `SOutpostMenuWidget` (reines Slate, ZOrder 50), `FOutpostMenuInputProcessor` (Maus, Tastatur, Controller, automatische Geräteerkennung, Escape/Menu-Umschaltung), `FOutpostDogTagPendulum` (exakte Pendelphysik aus `marken.js` mit Kollision, Kugelkette, Maus-Anstoß und Stillstand bei `bFewerFlashes`), `UOutpostUnstuckComponent` (replizierter Server-RPC mit serverseitiger Prüfung auf Lebenszustand, Cooldown und freien Post-Relief-Spawn) sowie vollständige Anbindung an `UOutpostSessionSubsystem` (`Play()`, `PlayOffline()`, `Cancel()`, `QuitToMenu()`, `QuitGame()`, `OnStateChanged()`, Inline-Suche mit „Abbrechen“, Reconnect-Overlay mit Sekunden-Countdown bis zum Offline-Angebot — ohne jemals Serveradresse oder Spielerschlüssel anzuzeigen).
- `game/Content/Data/menu.json` — alle Layout-, Farb-, Pendel-, Auflösungs-, Tastenbelegungs- (inkl. Shift+Strg Rutschen, `V` Perspektive-Test, `F4` Kamerawackeln) und EN/DE-Lokalisierungswerte (ohne `Edit interface`, ohne unfertige gemalte HUD-Varianten; für Perspektive nur ein reservierter Platz in `FOutpostSettingsData`).
- `game/Content/Data/credits.txt` — Mitwirkende-Textdatei mit allen Jam-Pflichtangaben zu KI-Werkzeugen, Schriften, fremden Assets, Lizenzen und Unreal-EULA-Hinweisen.
- `game/Content/Data/Menu/` (`bg_main.jpg`, `title_logo.png`, `tag_intact.png`, `tag_seam.png`, `emblem.png`) — ausschließlich aus `_bmad-output/concept-art-titel/` übernommen und verkleinert, zusammen **600 KiB** (Budget: <= 8 MB).
- `game/Content/Fonts/Rokkitt[wght].ttf`, `game/Content/Fonts/OFL-Rokkitt.txt` — aus `_bmad-output/interface/schriften/rokkitt/` übernommen und in `_bmad-output/technik/ki-und-assets.md` eingetragen.
- `game/Source/Outpost/Tests/OutpostMenuTests.cpp` — 6 Automatisierungstests (`Outpost.Menu.*`): strikte `menu.json`- & Asset-Prüfung, EN/DE-Lokalisierung, Auflösungen (1080p, 1440p, 4K, 21:9), Pendelphysik & Reduced Motion, Settings-Persistenz & Tasten-/Chord-Konflikte, Unstuck-Serverregeln sowie Session-Overlay- & neue Tasten-Tests (`V`, `F4`).

## Bordmittel-Entscheidung

- **Display, Auflösung, Vollbild, V-Sync, Bildrate, Qualität:** Unreals Kernklasse `UGameUserSettings` (kein Plugin nötig).
- **Farbschwäche, Audio-Stummschaltung, Eingabe-Abfangen:** `FSlateRenderer::SetColorVisionDeficiencyType`, `FApp::SetVolumeMultiplier` / `SetUnfocusedVolumeMultiplier`, `FAudioDevice::SetTransientPrimaryVolume`, `IInputProcessor`.
- **Enhanced Input nicht aktiviert:** In UE 5.9.0-release ist `EnhancedInput` ein Engine-Plugin (`Engine/Plugins/EnhancedInput/EnhancedInput.uplugin`, zieht `DataValidation` und 3 Module nach), während `game/Outpost.uproject` `DisableEnginePluginsByDefault: true` setzt und `OutpostCharacter.cpp` auf `jam/spiel` weiterhin `UInputComponent` nutzt. Die Umbelegung und Konfliktprüfung liegt daher pluginfrei in `UOutpostSettings` (Tastatur+Maus inkl. Maustasten/Mausrad sowie Controller inkl. Chord-Modifier `LB + ...` / `L3 + R3`).

## Benötigte kleine Verdrahtungs-Änderungen auf `jam/spiel`

Die bestehenden Dateien wurden nur gelesen. Für die volle Anbindung im laufenden Spiel bitte in `jam/spiel` ergänzen:

1. **`game/Source/Outpost/OutpostHud.cpp` (`UpdateSnapshot`):**
   - `outpost.HudVariant` auslesen (analog zu `outpost.HudAmmoMode`), damit der Umschalter `Line` / `Strip` im Reiter *Interface* direkt greift. (`outpost.HudScale`, `outpost.HudAmmoMode` und `outpost.HudLang` greifen bereits ohne Änderung!)
   - Optional `outpost.StrongTextOutlines` und `outpost.StreamMode` bei Textumrissen bzw. Spielernamen berücksichtigen.
2. **`game/Source/Outpost/OutpostCharacter.cpp`:**
   - In `SetupPlayerInputComponent` / `Tick`: Tastenbelegungen aus `UOutpostSettings::Get(this)->FindBinding(...)` (und Controller-Eingaben), `outpost.MouseSensitivity`, `outpost.MouseAimSensitivity`, `outpost.InvertMouseY`, `outpost.Fov` und `outpost.HoldToSprint` lesen, sowie Eingaben ignorieren solange `UOutpostMenuSubsystem::Get(this)->IsMenuOpen()` aktiv ist.
3. **`game/Source/Outpost/OutpostGameMode.cpp` (oder `OutpostCharacter.cpp`):**
   - Im Konstruktor von `AOutpostCharacter` (oder beim `PostLogin` am `APlayerController`) eine `UOutpostUnstuckComponent` anlegen, damit auch reine Remote-Clients (ohne Listen-Server-Authority) Unstuck per Server-RPC auslösen können.
4. **`game/Source/Outpost/OutpostAudio.cpp`:**
   - `Volume` beim Abspielen mit `outpost.VolumeSfx` (bzw. `outpost.VolumeUi`) multiplizieren (`MasterVolume` und `MuteInBackground` wirken bereits engineweit über `FApp` / `FAudioDevice`).

## Geprüfte Unreal-5.9.0-release-Quelldateien (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`)

- `Engine/Plugins/EnhancedInput/EnhancedInput.uplugin`
- `Engine/Plugins/EnhancedInput/Source/EnhancedInput/Public/UserSettings/EnhancedInputUserSettings.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameUserSettings.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/PlayerController.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/Engine.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/GameInstance.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/GameViewportClient.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/World.h`
- `Engine/Source/Runtime/Engine/Classes/Components/ActorComponent.h`
- `Engine/Source/Runtime/Engine/Classes/Kismet/KismetSystemLibrary.h`
- `Engine/Source/Runtime/Engine/Classes/Kismet/GameplayStatics.h`
- `Engine/Source/Runtime/Engine/Public/AudioDevice.h`
- `Engine/Source/Runtime/Engine/Public/AudioDeviceHandle.h`
- `Engine/Source/Runtime/Engine/Public/AudioDeviceManager.h`
- `Engine/Source/Runtime/Engine/Public/Subsystems/GameInstanceSubsystem.h`
- `Engine/Source/Runtime/Engine/Public/Subsystems/SubsystemCollection.h`
- `Engine/Source/Runtime/Engine/Public/Tickable.h`
- `Engine/Source/Runtime/InputCore/Classes/InputCoreTypes.h`
- `Engine/Source/Runtime/SlateCore/Public/Input/Events.h`
- `Engine/Source/Runtime/SlateCore/Public/Widgets/SWidget.h`
- `Engine/Source/Runtime/SlateCore/Public/Styling/SlateBrush.h`
- `Engine/Source/Runtime/SlateCore/Public/Fonts/SlateFontInfo.h`
- `Engine/Source/Runtime/SlateCore/Public/Rendering/RenderingCommon.h`
- `Engine/Source/Runtime/SlateCore/Public/Rendering/SlateRenderer.h`
- `Engine/Source/Runtime/SlateCore/Public/Rendering/DrawElements.h`
- `Engine/Source/Runtime/Slate/Public/Framework/Application/SlateApplication.h`
- `Engine/Source/Runtime/Slate/Public/Framework/Application/IInputProcessor.h`
- `Engine/Source/Runtime/ApplicationCore/Public/GenericPlatform/GenericWindow.h`
- `Engine/Source/Runtime/ApplicationCore/Public/GenericPlatform/GenericPlatformApplicationMisc.h`
- `Engine/Source/Runtime/Core/Public/CoreGlobals.h`
- `Engine/Source/Runtime/Core/Public/CoreMinimal.h`
- `Engine/Source/Runtime/Core/Public/Misc/App.h`
- `Engine/Source/Runtime/Core/Public/Misc/ConfigCacheIni.h`
- `Engine/Source/Runtime/Core/Public/Misc/Paths.h`
- `Engine/Source/Runtime/Core/Public/Internationalization/Internationalization.h`
- `Engine/Source/Runtime/Core/Public/Internationalization/Text.h`
- `Engine/Source/Runtime/JsonUtilities/Public/JsonObjectConverter.h`
