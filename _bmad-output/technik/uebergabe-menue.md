# Übergabe Auftrag I3: Hauptmenü, Escape-Menü, Einstellungen und Mitwirkende

**Status:** geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC; bereit für Kompilierung und `Automation RunTests Outpost.Menu` durch die Programmierung).
**Branch:** `jam/menue`

## Korrekturen aus der Gegenprüfung (gpt-6.3-astra, Funde 1–11)

| Nr. | Priorität | Status | Umsetzung |
| --- | --- | --- | --- |
| 1 | Hoch | **behoben** | `OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(SessionState, bAutoOpenAllowed)` stellt nach jedem Weltwechsel exakt den Sitzungszustand her (`PlayingOnline`/`PlayingOffline` -> Menü bleibt geschlossen, `Reconnecting`/`ReconnectTimedOut` -> `ConnectionOverlay`, `SearchingServer` -> `MainMenu` mit Inline-Suche, `Idle` -> `MainMenu` nur wenn Auto-Open erlaubt). Mit Unit-Tests abgedeckt. |
| 2 | Hoch | **behoben** | Beim Öffnen eines Menüs ruft `ApplyInputModeForScreen()` `PC->FlushPressedKeys()`, `PC->SetIgnoreMoveInput(true)`, `PC->SetIgnoreLookInput(true)` (balanciert über `bMenuInputLockApplied` + `ReleaseMenuInputLock()`) und `FInputModeUIOnly` statt `FInputModeGameAndUI` auf; `FOutpostMenuInputProcessor` konsumiert bei offenem Menü auch `KeyUp` und `Analog`. Das Spiel läuft online ohne Pause weiter, aber Bewegung/Dauerfeuer/Kamera-Look bleiben nicht hängen. (Hinweis für `OutpostCharacter::Tick` unten.) |
| 3 | Hoch | **behoben (Abfrage + Ereignis fertig; Anschluss in `OutpostCharacter` unten)** | `UOutpostSettings` bietet jetzt `OnBindingsChanged`, `GetPrimaryKeyForAction(Device, ActionId)`, `GetModifierKeyForAction(Device, ActionId)`, `GetBindingsForAction(ActionId)`, `IsActionMatchingKey(ActionId, Key, HeldMod)` und `IsActionPressed(PC, ActionId)`. Genauer C++-Anschluss für `OutpostCharacter` steht im Abschnitt unten. Zusätzlich wurde die Tastenliste an `origin/main` (`menue.js` + `game-design.md`) angepasst: `E` Benutzen, `N` Brille, `G` Gerät, `Tab` gehalten Alles anzeigen, `C` Figur, `B` Tasche, `F` Ansehen, `L` Questbuch, `M` Karte, `V` Perspektive (Test), `F4` Kamerawackeln; am Controller D-Pad hoch Brille (halten: alles anzeigen), runter Gerät, rechts Tasche, View Karte (halten: Quests), ohne feste Belegung für Rennen/Hocken. |
| 4 | Hoch | **behoben** | Bildschirmmodus und Auflösung wenden `ApplyVideoModeForConfirmation(...)` vorläufig ohne `ConfirmVideoMode()` und ohne Disk-Speicherung an und öffnen ein modales 15-Sekunden-Bestätigungs-Overlay (`Behalten` / `Zurücksetzen`, Standardfokus auf `Zurücksetzen`, `Esc`/`B` setzt sofort zurück). Läuft der Timer ab, stellt `TickPendingVideoModeConfirm(DeltaTime)` automatisch über `RevertPendingVideoMode()` den letzten bestätigten Modus wieder her. |
| 5 | Hoch | **behoben** | `game/Content/Data/credits.txt` gegen `origin/main:_bmad-output/ki-und-assets-protokoll.md` abgeglichen: `YouTube with Gemini`, `Context7`, `Council (GPT 6.3 Astra, Claude Opus 5.6, Gemini 4 Neon)`, `Pillow`, `Noto Sans` (inkl. Thai/SC/TC/JP/KR), `three.js`/`esbuild` und alle CC0-Urheber ergänzt. Modelle unter Freigabevorbehalt (9 Poly-Haven-Modelle + `Ground037`) stehen im eigenen Abschnitt unten und nicht vorzeitig in `credits.txt`. Neues Prüfskript: `game/tools/check_credits.py`. |
| 6 | Mittel | **behoben** | Toter Zweig in `SOutpostMenuWidget::Navigate` entfernt: Bei offenen Credits scrollen Pfeil hoch/runter, D-Pad hoch/runter und linker Stick direkt; zusätzlich funktionieren `PageUp`/`PageDown`/`Home`/`End` und der rechte Stick (`Gamepad_RightY`). |
| 7 | Mittel | **behoben** | `UOutpostMenuSubsystem` bindet `FGameModeEvents::OnGameModePostLoginEvent()` (auch auf Dedicated Servern) sowie `EnsureServerUnstuckComponents(World)` beim Weltstart und legt `UOutpostUnstuckComponent` automatisch auf dem Server repliziert an jedem `APlayerController` an — ohne dass `OutpostGameMode.cpp` geändert werden muss. |
| 8 | Mittel | **behoben** | Feste Werte `r.MotionBlurQuality=0` und `r.VSync=0` aus `[SystemSettings]` in `game/Config/DefaultEngine.ini` entfernt; Voreinstellung (`false`) und Laufzeitumschaltung erfolgen über `UOutpostSettings` (`UGameUserSettings` + CVar). |
| 9 | Mittel | **behoben** | `SOutpostMenuWidget::ResetTransientInputState()`, `OnFocusLost()`, `OnMouseCaptureLost()`, `HandleMouseButtonUpEvent` und `FSlateApplication::Get().OnApplicationActivationStateChanged()` (+ `IsActive()`-Sicherheitsnetz in `StepAnimations`) setzen Ziehen von Reglern, gehaltene Analog-Sticks, Chord-Modifier und Zeiger-Delta bei Alt-Tab/Fokusverlust sofort zurück. |
| 10 | Mittel | **behoben** | `Outpost.Menu.ConfigAssetsAndLocalization` weist Git-LFS-Zeiger explizit ab, dekodiert jedes Menübild wirklich mit `FImageUtils::DecompressImage(...)` (`SizeX > 0 && SizeY > 0 && RawData.Num() > 0`), prüft alle Pflichtangaben in `credits.txt` einzeln (inkl. Ausschluss noch nicht freigegebener Assets) und prüft, dass `DefaultEngine.ini` `r.VSync`/`r.MotionBlurQuality` nicht mehr sperrt. |
| 11 | Mittel | **behoben** | `#include "Engine/World.h"` direkt in `OutpostMenu.h` eingebunden; alle 4 Vorkommen von veraltetem `EKeys::Virtual_Accept` durch `EKeys::Virtual_Gamepad_Accept.GetVirtualKey()` ersetzt. |

---

## Modelle und Texturen unter Freigabevorbehalt (NICHT in `credits.txt`, erst nach Freigabe)

Die folgenden Assets aus `origin/main:_bmad-output/ki-und-assets-protokoll.md` tragen den Status **„nach Freigabe“**. Sie stehen bewusst **noch nicht** in `game/Content/Data/credits.txt` und müssen dort erst ergänzt werden, sobald sie freigegeben und tatsächlich im Spiel enthalten sind (geprüft durch `game/tools/check_credits.py`):

- **Poly Haven — 9 gescannte Modelle (CC0 1.0, `polyhaven.com`, Urheber laut `pflanzen/ki-und-assets.md` und `welt-modelle/ki-und-assets.md` auf den Fachbranches):**
  1. `Tree Stump 01`
  2. `Root Cluster 01`
  3. `Single Root`
  4. `Bark Debris 01`
  5. `Rock Moss Set 01`
  6. `Fern 02`
  7. `Moss 01`
  8. `Sand Rocks Small 01`
  9. `Modular Electric Cables`
- **ambientCG — Waldboden-Textur (CC0 1.0, `ambientcg.com`):**
  10. `Ground037` (Lennart Demes) — Waldboden der Referenzecke

---

## Neue und aktualisierte Dateien (Auftrag I3 + Korrekturen)

- `game/Source/Outpost/OutpostSettings.h`, `game/Source/Outpost/OutpostSettings.cpp` — `UOutpostSettings` (`UGameInstanceSubsystem`), sofortige Anwendung und Persistenz (`UGameUserSettings` + `Saved/Config/OutpostSettings.json`), 15-Sekunden-Bestätigung mit automatischem Rückfall für Bildschirmmodus & Auflösung, Tasten- und Controller-Chord-Umbelegung mit Konflikterkennung, Abfrage-API (`GetPrimaryKeyForAction`, `GetModifierKeyForAction`, `GetBindingsForAction`, `IsActionMatchingKey`, `IsActionPressed`) + `OnBindingsChanged`, Kopplung an HUD-/Effekt-CVars und Farbsehschwäche-Filter.
- `game/Source/Outpost/OutpostMenu.h`, `game/Source/Outpost/OutpostMenu.cpp` — `UOutpostMenuSubsystem`, `SOutpostMenuWidget` (reines Slate, ZOrder 50), `FOutpostMenuInputProcessor`, `FOutpostDogTagPendulum`, `UOutpostUnstuckComponent` (automatisch serverseitig am `APlayerController` angelegt via `FGameModeEvents::OnGameModePostLoginEvent()`), `UOutpostSessionSubsystem`-Anbindung inkl. weltwechsel-sicherer Wiederherstellung nach Sitzungszustand, 15-s-Display-Bestätigungs-Overlay, Fokusverlust-/Alt-Tab-Reset und Tastatur-/Controller-Scroll für Mitwirkende.
- `game/Config/DefaultEngine.ini` — feste Blockierer `r.MotionBlurQuality=0` und `r.VSync=0` aus `[SystemSettings]` entfernt.
- `game/Content/Data/menu.json` — Layout, Farben, Pendel, Auflösungen, aktualisierte Tasten-/Controller-Standards (`menue.js` + `game-design.md`) und EN/DE-Texte (inkl. Display-Bestätigung).
- `game/Content/Data/credits.txt` — vollständige Jam-Pflichtangaben zu KI-Werkzeugen, Schriften, fremden Assets, Lizenzen und Unreal-EULA-Hinweisen (ohne noch nicht freigegebene Assets).
- `game/tools/check_credits.py` — Prüfskript zum Abgleich von `credits.txt` (und dem Freigabevorbehalt-Abschnitt oben) gegen `_bmad-output/ki-und-assets-protokoll.md`.
- `game/Content/Data/Menu/` (`bg_main.jpg`, `title_logo.png`, `tag_intact.png`, `tag_seam.png`, `emblem.png`) — verkleinert aus `_bmad-output/concept-art-titel/`, zusammen **600 KiB** (<= 8 MB).
- `game/Content/Fonts/Rokkitt[wght].ttf`, `game/Content/Fonts/OFL-Rokkitt.txt` — in `_bmad-output/technik/ki-und-assets.md` eingetragen.
- `game/Source/Outpost/Tests/OutpostMenuTests.cpp` — Automatisierungstests (`Outpost.Menu.*`) inkl. echter Bild-Dekodierung (`FImageUtils::DecompressImage`), LFS-Abweisung, Einzelprüfung der `credits.txt`-Pflichtangaben, `DefaultEngine.ini`-Prüfung, Weltwechsel-Wiederherstellung nach Sitzungszustand, 15-s-Videomodus-Timeout/Confirm, Binding-Abfrage-API und `OnBindingsChanged`.

---

## Genauer Anschluss in `jam/spiel` (insbesondere Fund 3 für `OutpostCharacter`)

Die bestehenden Dateien auf `jam/spiel` wurden nur gelesen. Für den Anschluss:

1. **`game/Source/Outpost/OutpostCharacter.h` & `.cpp` (Fund 3 — dynamische Tasten- & Controller-Belegung + Look-Sperre bei offenem Menü):**
   - Im Header ein `FDelegateHandle BindingsChangedHandle;` und eine Hilfsmethode `void RebuildPlayerInputBindings();` ergänzen.
   - In `SetupPlayerInputComponent(UInputComponent* Input)` zuerst `RebuildPlayerInputBindings()` aufrufen und `UOutpostSettings::Get(this)->OnBindingsChanged.AddUObject(this, &AOutpostCharacter::RebuildPlayerInputBindings)` abonnieren (in `EndPlay` wieder entfernen).
   - In `RebuildPlayerInputBindings()`:
     ```cpp
     UInputComponent* Input = InputComponent;
     const UOutpostSettings* Settings = UOutpostSettings::Get(this);
     if (!Input || !Settings) { return; }
     Input->KeyBindings.Reset();
     MoveInput = FVector2D::ZeroVector;
     bSprint = false; bAim = false; bCrouchHeld = false; StopFire();

     auto BindAction = [&](const TCHAR* ActionId, EInputEvent Event, TFunction<void()> Fn)
     {
         for (const FOutpostActionBinding& B : Settings->GetBindingsForAction(ActionId))
         {
             const FKey Primary = B.GetPrimaryFKey();
             const FKey Mod = B.GetModifierFKey();
             if (!Primary.IsValid()) { continue; }
             FInputKeyBinding KB(FInputChord(Primary), Event);
             KB.KeyDelegate.GetDelegateForManualSet().BindLambda([this, Mod, Fn]()
             {
                 if (Mod.IsValid())
                 {
                     const APlayerController* PC = GetController<APlayerController>();
                     if (!PC || !PC->IsInputKeyDown(Mod)) { return; }
                 }
                 Fn();
             });
             KB.bConsumeInput = false;
             Input->KeyBindings.Add(MoveTemp(KB));
         }
     };
     ```
     Damit greifen alle umbelegten Tasten (`MoveForward`, `MoveBack`, `MoveLeft`, `MoveRight`, `Sprint`, `Jump`, `Crouch`, `Prone`, `Dodge`, `Fire`, `Aim`, `Reload`, `SwapWeapons`, `Pistol`, `Use`, `TogglePerspective`, `ToggleCameraShake`, `Ability1`..`Ability9` usw.) für Tastatur/Maus **und** Controller (inkl. `LB + ...` / `L3 + R3`-Chords) sofort nach jeder Umbelegung!
   - Für gehaltene Zustände (`MoveForward/Back/Left/Right`, `Sprint`, `Aim`, `Fire`, `Crouch`) alternativ direkt im `Tick` abfragen: `Settings->IsActionPressed(Player, TEXT("MoveForward"))` — damit können gehaltene Tasten auch nach Umbelegung oder Menü-Öffnung niemals aus dem Takt geraten!
   - In `AOutpostCharacter::Tick`: direkt nach `if (Player && IsAlive())` prüfen `if (Player->IsLookInputIgnored()) { /* keine Maus-/Stick-Kameradrehung, MoveInput ignorieren */ }`, sowie `outpost.MouseSensitivity`, `outpost.MouseAimSensitivity`, `outpost.InvertMouseY`, `outpost.Fov` und `outpost.HoldToSprint` auslesen.
2. **`game/Source/Outpost/OutpostHud.cpp` (`UpdateSnapshot`):**
   - `outpost.HudVariant` auslesen (analog zu `outpost.HudAmmoMode`). (`outpost.HudScale`, `outpost.HudAmmoMode` und `outpost.HudLang` greifen bereits direkt.)
3. **`game/Source/Outpost/OutpostAudio.cpp`:**
   - `Volume` beim Abspielen mit `outpost.VolumeSfx` bzw. `outpost.VolumeUi` multiplizieren (`MasterVolume` und `MuteInBackground` wirken bereits engineweit).
4. **Unstuck (`OutpostGameMode.cpp`):** Keine Änderung mehr nötig — `UOutpostMenuSubsystem` legt `UOutpostUnstuckComponent` jetzt selbst per `FGameModeEvents::OnGameModePostLoginEvent()` auf dem Server an jedem `APlayerController` an.

---

## Geprüfte Unreal-5.9.0-release-Quelldateien (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`)

- `Engine/Plugins/EnhancedInput/EnhancedInput.uplugin`
- `Engine/Plugins/EnhancedInput/Source/EnhancedInput/Public/UserSettings/EnhancedInputUserSettings.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/Controller.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameModeBase.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameUserSettings.h`
- `Engine/Source/Runtime/Engine/Private/GameUserSettings.cpp`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/PlayerController.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/Engine.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/GameInstance.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/GameViewportClient.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/RendererSettings.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/Scene.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/World.h`
- `Engine/Source/Runtime/Engine/Classes/Components/ActorComponent.h`
- `Engine/Source/Runtime/Engine/Classes/Kismet/KismetSystemLibrary.h`
- `Engine/Source/Runtime/Engine/Classes/Kismet/GameplayStatics.h`
- `Engine/Source/Runtime/Engine/Public/AudioDevice.h`
- `Engine/Source/Runtime/Engine/Public/AudioDeviceHandle.h`
- `Engine/Source/Runtime/Engine/Public/AudioDeviceManager.h`
- `Engine/Source/Runtime/Engine/Public/ImageUtils.h`
- `Engine/Source/Runtime/Engine/Public/Subsystems/GameInstanceSubsystem.h`
- `Engine/Source/Runtime/Engine/Public/Subsystems/SubsystemCollection.h`
- `Engine/Source/Runtime/Engine/Public/Tickable.h`
- `Engine/Source/Runtime/ImageCore/Public/ImageCore.h`
- `Engine/Source/Runtime/ImageWrapper/Public/IImageWrapper.h`
- `Engine/Source/Runtime/ImageWrapper/Public/IImageWrapperModule.h`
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
- `Engine/Source/Runtime/Core/Public/CoreGlobals.h`
- `Engine/Source/Runtime/Core/Public/CoreMinimal.h`
- `Engine/Source/Runtime/Core/Public/HAL/IConsoleManager.h`
- `Engine/Source/Runtime/Core/Public/Misc/App.h`
- `Engine/Source/Runtime/Core/Public/Misc/ConfigCacheIni.h`
- `Engine/Source/Runtime/Core/Public/Misc/Paths.h`
- `Engine/Source/Runtime/Core/Public/Internationalization/Internationalization.h`
- `Engine/Source/Runtime/Core/Public/Internationalization/Text.h`
- `Engine/Source/Runtime/JsonUtilities/Public/JsonObjectConverter.h`
