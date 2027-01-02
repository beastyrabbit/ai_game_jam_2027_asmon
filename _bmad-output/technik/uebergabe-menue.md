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

## Zweite Gegenprüfung (`d3311b6`, 11 Punkte) & neue Eingabeklasse `OutpostInputRouter`

| Nr. | Priorität | Status | Umsetzung |
| --- | --- | --- | --- |
| 1 | Hoch | **behoben** | `UOutpostMenuSubsystem::OnResetGameplayInput`, `UOutpostInventoryUiSubsystem::OnResetGameplayInput` und `UOutpostInputRouter::OnResetGameplayInput()` feuern beim Öffnen jedes Menüs/Fensters (sowie Fokusverlust/Weltwechsel) sofort ein zentrales Reset-Ereignis und lassen alle gehaltenen Aktionen (`Fire`, `Aim`, `Sprint`, `Move*`, `Crouch`, …) sauber los. |
| 2 | Hoch | **behoben** | Neue fertige Klasse **`UOutpostInputRouter`** + testbarer Kern **`FOutpostInputRouterCore`** in `game/Source/Outpost/OutpostInputRouter.{h,cpp}` + Tests `Tests/OutpostInputRouterTests.cpp`: kennt alle Tastatur-/Controller-Aktionen aus `UOutpostSettings` (inkl. Live-Umbelegung), bevorzugt Kombinationen (`LB+X` löst `Ability4` aus, niemals `Reload`), merkt sich die aktive Aktion pro Taste bis zum Loslassen (auch wenn `LB` zuerst losgelassen wird), unterscheidet Kurz/Lang (`X`: `Reload`/`Use`, Kreuz hoch: `Goggles`/`ShowEverything`, `View`: `Map`/`Quests`) und hält Move-Stick (`GetMoveStick` / `GetCombinedMoveInput`) und Look-Stick (`GetLookStick`) streng getrennt. Exakter Anschluss für `OutpostCharacter` unten. |
| 3 | Hoch | **behoben** | `Grok Build (Grok 4.7)` und `Grok Imagine (grok-imagine-image-2.0)` in `game/Content/Data/credits.txt` ergänzt. `game/tools/check_credits.py` wertet jetzt **alle Zeilen** beider Tabellen in `_bmad-output/ki-und-assets-protokoll.md` dynamisch aus; jeder neue/unbekannte Eintrag ohne Entsprechung in `credits.txt` schlägt sofort fehl. |
| 4 | Hoch | **behoben** | 15-s-Videodialog in `OutpostMenu.cpp` ist strikt modal: `ProcessPreAnalog`, `StepAnimations`, `OnMouseMove` und `OnMouseWheel` blockieren Navigation/Hover/Scroll dahinter komplett (Stick schaltet nur noch zwischen `Zurücksetzen` und `Behalten`). Bei Verbindungsabbruch (`Reconnecting`/`ReconnectTimedOut`) setzt `HandleSessionStateChanged` den vorläufigen Videomodus sofort über `RevertPendingVideoMode()` zurück. |
| 5 | Hoch | **behoben** | `UOutpostSettings::SetStorageFileOverrideForTests(...)` ergänzt; `OutpostMenuTests.cpp` nutzt jetzt eine eigene isolierte Test-`UGameInstance` und eine temporäre Einstellungsdatei unter `Saved/AutomationTemp/` statt `GetTransientPackage()` und echter User-Einstellungen. |
| 6 | Mittel | **behoben** | `game/Config/DefaultEngine.ini:7` auf `r.DefaultFeature.MotionBlur=True` gesetzt; Anfangsqualität `r.MotionBlurQuality=0` setzt `UOutpostSettings` beim Start (`bMotionBlur = false`). Hinweis zu `F1`/`F2` in `OutpostCharacter.cpp:220–226` unten ergänzt. |
| 7 | Mittel | **behoben** | `OutpostSettingsRules::EnsureRequiredBindings` gibt bestehenden Nutzer-Belegungen Vorrang: kollidiert eine neu hinzugekommene Standardtaste mit einer vorhandenen Belegung, wird die neue Aktion leer (`unbound`) angelegt und im Menü rot markiert. Mit Unit-Test abgedeckt. |
| 8 | Mittel | **behoben** | `SOutpostMenuWidget::ProcessPreMouseUp` löscht `DraggingSliderIndex` nicht mehr vor `OnMouseButtonUp`, sodass `OnMouseButtonUp` sauber `.ReleaseMouseCapture()` ausführt. |
| 9 | Mittel | **behoben** | Binäre LFS-Zeiger-Prüfung per `FMemory::Memcmp` mit fester Präfix-Länge statt `UTF8_TO_TCHAR`-Stringbau in `OutpostMenuTests.cpp` und `OutpostInventoryUiTests.cpp`. |
| 10 | Mittel | **behoben** | `game/Source/Outpost/OutpostHud.cpp` erweitert: Weltkarte (`M`) lässt sich am Controller über `B` (`Gamepad_FaceButton_Right`), `View` (`Gamepad_Special_Left`) und `Menu` (`Gamepad_Special_Right`) schließen (sowie mit `View` umschalten und D-Pad/Trigger bedienen). |
| 11 | Mittel | **behoben** | In `UOutpostMenuSubsystem::Tick` wird im Fall `EOutpostMenuScreen::Closed` nach Weltwechsel jetzt immer explizit `ApplyInputModeForScreen()` (`FInputModeGameOnly` + `SetShowMouseCursor(false)`) aufgerufen, sodass der Viewport nach einem Travel nie Eingaben blockiert. |

---

## Genauer Anschluss in `jam/spiel` (`OutpostCharacter` an `OutpostInputRouter` + `F1`/`F2`)

1. **`game/Source/Outpost/OutpostCharacter.h` & `.cpp` — fertiger Anschluss an `UOutpostInputRouter` (Punkte 1 & 2):**
   - Im Header: `FDelegateHandle InputResetHandle;` und `TArray<TPair<FName, FDelegateHandle>> RouterActionHandles;` (sowie `void ResetHeldInputs();`).
   - In `BeginPlay()` (für `IsLocallyControlled()`, alternativ in `SetupPlayerInputComponent`):
     ```cpp
     if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
     {
         auto Bind = [&](const TCHAR* Act, TFunction<void(bool)> Fn)
         {
             RouterActionHandles.Emplace(FName(Act), Router->BindAction(FName(Act), MoveTemp(Fn)));
         };
         auto BindPressed = [&](const TCHAR* Act, TFunction<void()> Fn)
         {
             RouterActionHandles.Emplace(FName(Act), Router->BindActionPressed(FName(Act), MoveTemp(Fn)));
         };
         Bind(TEXT("Fire"),   [this](bool b) { b ? StartFire() : StopFire(); });
         Bind(TEXT("Aim"),    [this](bool b) { bAim = b; });
         Bind(TEXT("Sprint"), [this](bool b) { bSprint = b; if (b) { StandUp(); } });
         Bind(TEXT("Crouch"), [this](bool b) { bCrouchHeld = b; bProneWanted = false; });
         BindPressed(TEXT("Jump"),        [this]() { IsCrouched() ? StandUp() : Jump(); });
         BindPressed(TEXT("Prone"),       [this]() { bProneWanted = !bProneWanted; });
         BindPressed(TEXT("Dodge"),       [this]() { Dodge(); });
         BindPressed(TEXT("Reload"),      [this]() { StartReload(); });
         BindPressed(TEXT("SwapWeapons"), [this]() { SelectWeapon(1 - WeaponIndex); });
         BindPressed(TEXT("Pistol"),      [this]() { SelectWeapon(1); });
         // Weitere Aktionen (Use, Goggles, Device, ShowEverything, Ability1..9, TogglePerspective, ToggleCameraShake) identisch anmelden.
         InputResetHandle = Router->OnResetGameplayInput().AddUObject(this, &AOutpostCharacter::ResetHeldInputs);
     }
     ```
   - `ResetHeldInputs()` (löscht Dauerfeuer und alle gehaltenen Zustände zuverlässig auch unter `FInputModeUIOnly`):
     ```cpp
     void AOutpostCharacter::ResetHeldInputs()
     {
         StopFire();
         bAim = false;
         bSprint = false;
         bCrouchHeld = false;
         MoveInput = FVector2D::ZeroVector;
     }
     ```
   - In `EndPlay()`: alle Handles über `Router->UnbindAction(Pair.Key, Pair.Value)` und `Router->OnResetGameplayInput().Remove(InputResetHandle)` entfernen.
   - In `Tick(float DeltaSeconds)`:
     - Bewegung über `const FVector2f Move = Router ? Router->GetCombinedMoveInput() : FVector2f(MoveInput);` (kombiniert umbelegbares WASD + linken Stick!).
     - Controller-Kamera über `const FVector2f Look = Router ? Router->GetLookStick() : FVector2f::ZeroVector;` (streng getrennt vom Move-Stick!).
     - Bei `Player->IsLookInputIgnored()` keine Maus-/Stick-Kameradrehung anwenden.
   - **`OutpostCharacter.cpp:220–226` (`F1` / `F2`, Punkt 6):** Die Debug-Toggles `F1` (`r.VSync`) und `F2` (`r.MotionBlurQuality`) setzen CVars mit `ECVF_SetByConsole`, was `UOutpostSettings` (`ECVF_SetByGameSetting`) dauerhaft übersteuert. Bitte dort entfernen oder stattdessen über `UOutpostSettings` umschalten (wie `F4` über `ToggleCameraShakeEnabled()`).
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
- `Engine/Source/Runtime/Engine/Classes/Components/LightComponent.h`
- `Engine/Source/Runtime/Engine/Classes/Components/PointLightComponent.h`
- `Engine/Source/Runtime/Engine/Classes/Components/SceneCaptureComponent.h`
- `Engine/Source/Runtime/Engine/Classes/Components/SceneCaptureComponent2D.h`
- `Engine/Source/Runtime/Engine/Classes/Components/StaticMeshComponent.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/EngineTypes.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/TextureRenderTarget2D.h`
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

---

# Übergabe Auftrag I4b: Fenster Figur (`C`), Tasche (`B`), Boxen und Ansehen (`F`)

**Status:** geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC; bereit für Kompilierung und `Automation RunTests Outpost.InventoryUi` durch die Programmierung).
**Branch:** `jam/menue` (basierend auf `origin/jam/spiel` `678be57` + I3-Korrekturen `d3311b6`).

## Neue und aktualisierte Dateien (Auftrag I4b, angepasst an `678be57`)

- `game/Source/Outpost/OutpostInventoryUi.h`, `game/Source/Outpost/OutpostInventoryUi.cpp`:
  - **`UOutpostInventoryUiSubsystem`** (`UGameInstanceSubsystem`, `FTickableGameObject`) und **`SOutpostInventoryWidget`** (reines Slate, ZOrder 35 — über Kampf-HUD/Karte `10`, unter Haupt-/Escape-Menü `50`).
  - **`AOutpostPlayerState`-Anbindung (`678be57`):** Holt die Inventarkomponente über `AOutpostPlayerState::FindInventory(PC)` (nicht von der Figur), sodass Tasche, Ausrüstung, Seele und Ereignisse Tod und Respawn der Figur nahtlos überstehen.
  - **Optimistische Netz-Vorschau & Ablehnungen (`678be57`):** Abonniert zusätzlich `OnInventoryOpCompleted()` und korreliert laufende Anfragen über `GetLastClientRequestId()`. Meldet eine Netz-Anfrage `PendingServerApproval`, wird der Gegenstand am neuen Zielplatz leicht blass (`0.55` Alpha) angezeigt und springt bei Server-Ablehnung sofort zurück. Fachliche Ablehnungen (insbesondere letzte Pistole nicht ablegen `CannotUnequipLastSidearm`, leerer Waffensatz `EmptyWeaponSet`, feste Einbauten/Siegel nicht schreddern `CannotShredModifiedItem`, sowie `CannotShredSouledItem`, `BlockedInCombat`, `PlayerDead` usw.) werden kurz und nicht-blockierend mit deutschem/englischem Grund eingeblendet (`OutpostInventoryUiRules::FormatOpRejectionNotice`).
  - **Speicherwarnung (`678be57`):** Liest `WasLastSaveFailed()` / `GetLastSaveWarning()` und zeigt bei Schreibfehlern einen kleinen, unaufdringlichen Hinweisstreifen oben am Rand (nicht im Weg).
  - **Drei einzeln verschiebbare Fenster + Box-Fenster über dem laufenden Online-Spiel:** Figur (`C`), Tasche (`B`), Ansehen (`F`) und alle 5 Boxen als eigene verschiebbare 7-Spalten-Fenster mit Auto-Collect-Schalter. `Esc` schließt immer das oberste Fenster; Positionen bleiben in `Saved/Config/OutpostWindowLayout.json` erhalten. In der Grundstellung lassen Figur (links) und Tasche (rechts) die freie Mitte `CenterClearZone` aus `OutpostHudLayout::ComputeLayoutMetrics` auf 1080p, 1440p, 4K und 21:9 vollständig frei.
  - **Tasche & Raster:** 10-Spalten-Raster über `stoff.jpg`, eigene Größe (`w×h`) je Gegenstand aus `UOutpostItemDatabase`, Ziehen mit Maus oder Controller, Drehen mit `R` (bzw. `X`/`R3` am Controller), **grüne** (gültig) oder **rot diagonal gestreifte** (gesperrt) Zielvorschau via `OutpostInventoryUiRules::EvaluatePlacementValidity`, Kategorien-Filter, echte Text-Suche (`SearchBagItems`), „Aufräumen“ (`RequestAutoSort`), Klick auf Ausrüstungsplatz im Figur-Fenster filtert Tasche auf Passendes (`FilterBagItemsForEquipSlot`), Ziehen auf Eimer (`eimer`) schreddert (`RequestShredItem`), Vergleichs-Tooltip mit grünen/roten Differenzen.
  - **Ansehen (`Inspect`) mit On-Demand-3D-Vorschau:** `AOutpostInspectStageActor` mit `USceneCaptureComponent2D` (`bCaptureEveryFrame = false`, `bCaptureOnMovement = false`, `PRM_UseShowOnlyList`, `SCS_FinalColorLDR`) + `UTextureRenderTarget2D` (`RTF_RGBA8_SRGB`): rendert **nur** solange das Fenster offen ist und ein `UStaticMesh` unter `itemMeshes` in `inventory_ui.json` existiert; beim Schließen sofort deaktiviert (0 GPU-Kosten). Gibt es noch kein 3D-Modell, zeigt die Bühne sauber das **gemalte Bild** (zoombar/drehbar + Zielbild-Umschalter „Zielen“).
  - **Waffen- & Rüstungs-Umbau + Seele:** 4 Waffenplätze (`Sight`, `Magazine`, `Charm`, `Seal`) mit Abnehmen für abnehmbare Teile und **1,1-s-Halteknopf** (`FOutpostHoldConfirmState`) für dauerhafte Siegel und Rüstungs-Einbauten (1/2/3 Plätze nach Seltenheit via `GetArmorModSlotCount`); manuelles „Seele erhöhen“ (`RequestRaiseSoul`) + Auswahl aus 3 servergerollten Boni (`PendingSoulChoices` -> `RequestChooseSoulBonus`).
  - **Serverautoritative Anbindung:** Liest über `UOutpostItemDatabase::Find()` und `UOutpostInventoryComponent`, abonniert `OnInventoryChanged()` und `OnSoulReadyChanged()`, und handelt **ausschließlich** über die `Request*`-Methoden mit `ExpectedSeq = Inv->GetTransactionSeq()`. Lehnt der Server ab, springt der Gegenstand ohne störende Fehlermeldung auf den autoritativen Zustand zurück.
  - **Volle Controller-Bedienung inkl. Raster-Verschieben & Drehen:** `D-Pad Right` öffnet Tasche, `LB`/`RB` wechseln Fenster (und nehmen gegriffene Gegenstände in offene Box-Fenster mit), D-Pad / linker Stick steuern den Fokus, `A` greift/platziert im Raster (`FOutpostGridGrabState`) oder hält 1,1 s zum Einbauen, `X`/`R3` dreht um 90°, `Y` öffnet Ansehen, rechter Stick dreht & `LT`/`RT` zoomen im Ansehen-Fenster, `B` bricht ab bzw. schließt das oberste Fenster.
  - **Schlichte prozedurale Umrisse als Platzhalter:** Für alle gesperrten Kategorien (`WeaponAttachment` — Visiere, Magazine, Anhänger, Siegel — sowie `ArmorMod`) werden schlichte Vektor-Umrisse in Slate gezeichnet; **keine** Dateien aus `ansehen/teile/` übernommen.
- `game/Content/Data/inventory_ui.json` — Layout, Farben, Seltenheitsfarben, Bild-Zuordnung (0 gesperrte `visier-*`/`magazin-*`/`haken-*`/`siegel-*`/`e-*`), `itemMeshes`-Konfiguration und vollständige EN/DE-Lokalisierung.
- `game/Content/Data/Inventory/` — 42 verkleinerte gemalte Gegenstandsbilder (PNG) + `buehne.jpg` + `stoff.jpg` aus `interface/ausruestung-2`, `fenster` und `fenster-2`, zusammen **3,36 MiB** (Budget: <= 6 MB).
- `game/Source/Outpost/OutpostMenu.cpp` — kleine Esc-Koordination (4 Zeilen), damit `Esc` bei offenen I4b-Fenstern zuerst das oberste Inventar-Fenster schließt, bevor das Escape-Menü öffnet.
- `game/Source/Outpost/Tests/OutpostInventoryUiTests.cpp` — 3 Automatisierungstests (`Outpost.InventoryUi.*`): strikte `inventory_ui.json`-Prüfung, echte Bild-Dekodierung (`FImageUtils::DecompressImage`) + LFS-Abweisung + Ausschluss gesperrter Anbauteil-Bilder + <= 6 MB Budget, EN/DE-Lokalisierung, `CenterClearZone`-Freihaltung auf 1080p/1440p/4K/21:9, Fensterpositions-Persistenz, 1,1-s-Halteknopf-Logik, Controller-Raster-Greifen/Verschieben/Drehen + serverautoritative `RequestMoveItem`/`ExpectedSeq`-Validierung gegen echtes `UOutpostInventoryComponent`.

## Benötigte kleine Verdrahtung auf `jam/spiel` für I4b

1. **Keine `OutpostCharacter`-Änderung mehr nötig für die Inventarkomponente:** Seit `678be57` sitzt `UOutpostInventoryComponent` bereits am `AOutpostPlayerState` und wird von `UOutpostInventoryUiSubsystem::GetInventory()` automatisch über `AOutpostPlayerState::FindInventory(PC)` gefunden.
2. **`game/Content/Data/inventory_ui.json` (`itemMeshes`):** Sobald 3D-`UStaticMesh`-Assets für Waffen/Rüstungen unter `game/Content/` eingepflegt sind, einfach `{ "defId": "karabiner", "meshAssetPath": "/Game/..." }` eintragen — die On-Demand-3D-Vorschau im Ansehen-Fenster aktiviert sich dann automatisch statt des gemalten Bildes.

---

## Auftrag I5 — Block 1: Spielbare Demo-Anzeigen (geschrieben, nicht kompiliert)

Vorab geliefert auf `jam/menue` nach Merge von `origin/jam/quests` (`6d45e0e`, Commit `5014016` inkl. Trennung des doppelten `DamageContributors`-Namens in `OutpostEnemy.h/.cpp` in `LootDamageContributors` für `AOutpostPlayerState` vs. `DamageContributors` für `AOutpostCharacter`):

### Geänderte & neue Dateien
- `game/Source/Outpost/OutpostHud.h`, `game/Source/Outpost/OutpostHud.cpp`
- `game/Content/Data/hud.json` (EN/DE-Strings für Funk-Präfix, Sprechen-Hinweis und Schlussbildschirm)
- `game/Source/Outpost/OutpostMenu.cpp`, `game/Source/Outpost/OutpostInputRouter.cpp` (`Hud->IsBlockingOverlayOpen()` verhindert Escape-Menü & blockt Spieleingaben bei offenem Schlussbildschirm)
- `game/Source/Outpost/Tests/OutpostDemoHudTests.cpp`

### Umgesetzte Punkte (Block 1)
1. **Echte Questdaten im HUD (auch in Shipping):** Platzhalterblock (`OutpostHud.cpp:2604–2621`) vollständig ersetzt. Liest live aus `UOutpostQuestSubsystem::GetPlayerSummary` / `AOutpostQuestState::FindPlayerSummary(LocalPlayerKey)` (ohne `bShowPlaceholders`-Gate). Zeigt alle verfolgten Quests (`TrackedQuests`, Slots `1..3`, Hauptquest Goldraute, Nebenquest dunkle Raute mit hellem Rand) mit Zähler (`2/3`) und Entfernung in Metern sowie die echten Zielmarker auf Minimap und Karte. Respektiert `bHideInHud`.
2. **Untertitel mit Sprechername:** Liest `UOutpostDialogSubsystem::GetCurrentSubtitle` (mit Sicherheitsnetz `AOutpostQuestState::GetDialogState`), lokalisiert über `OutpostDialogRules::SelectLocalizedText`. Zentriert oberhalb der Fähigkeitenleiste mit Sprechername in Gold (`RADIO · <Name>` / `FUNK · <Name>` bei `bRadio`), mehrzeiligem Wortumbruch und dunkler Hinterlegung.
3. **Benutzen-Hinweis in Reichweite:** `OutpostHudLayout::FindInteractPromptInRange` prüft alle offenen `Interact`-, `TalkTo`- und `CollectAndInstall`-Ziele gegen exakt dieselben Radien (`RadiusCm`) wie `NotifyPlayerInteractByKey` (Authority über `GetQuestbookEntries`, Remote-Client über `PrimaryQuestId`/`PrimaryObjectiveId`/`TrackedQuests` + lokal geladenes `UOutpostQuestData`). Zeigt eine klare Tastenplakette (`[E]  Take a rifle` / `[E]  Waffe nehmen`) mit der live umbelegbaren Taste aus `UOutpostSettings::FindBinding(..., "Use")` (Tastatur und Controller).
4. **Schlussbildschirm je Spieler (`bCampaignEnded`):** Wird strikt aus dem eigenen `LocalSummary.bCampaignEnded` ausgelöst (im Mehrspieler sieht jeder Spieler das Ende einzeln). Zeigt Titel (`EndingTitleEn`/`De`), aktive Spielzeit (`HH:MM:SS` / `MM:SS`), erledigte Quests (`CompletedQuestCount`), **„Weiterspielen“** und **„Hauptmenü“**. Modal mit Maus, Tastatur (`Pfeile`/`Tab`/`Enter`/`Esc`) und Controller (`D-Pad`/`Stick`/`A`/`B`); ruft beim Öffnen `UOutpostInputRouter::ResetAllGameplayInputs()`, `FlushPressedKeys()` und `SetIgnoreMoveInput/LookInput(true)` auf. Bei `outpost.QuestReset` (`bCampaignEnded == false`) wird der Einmal-Guard sauber zurückgesetzt.
5. **Automatisierte Tests:** `Outpost.DemoHud.ConfigAndFormatting`, `Outpost.DemoHud.InteractPromptAndBindings`, `Outpost.DemoHud.PerPlayerEndingAndSubtitles` in `game/Source/Outpost/Tests/OutpostDemoHudTests.cpp` (mit isolierter Test-`UGameInstance` und Temp-Einstellungsdatei).

### Hinweis für Block 2 (folgt als nächster Commit)
- Questbuch (`L`), Kartenfenster-Erweiterung (`M` mit Rahmen, verfolgter Questliste, Suchkreisen, Treppen-Übergängen, unbekannten Gebieten), 3-s-Gebietsname (im Kampf zurückgestellt) sowie Brille (`N`) und Gerät (`G`) in „Linie“ folgen direkt danach in einem eigenen Commit.
- **Kleine Bitte an den Quests-Thread für späteres Client-Questbuch:** `GetQuestbookEntries` liefert aktuell nur auf Server/Solo; für ein vollständiges Client-Questbuch müssten noch die unverfolgten aktiven & abgeschlossenen Einträge inkl. `GiverEn/De`, `GiverId`, `PlaceNameEn/De`, `PlaceImageId`, `SummaryEn/De`, `RewardEn/De`, `OrderHintEn/De` und aller `Steps[]` repliziert werden (Block 1 funktioniert auf Clients bereits vollständig über `FindPlayerSummary` + lokales `quests.json`).

---

## Auftrag I5 — Block 2: Questbuch, Kartenfenster, Gebietsname, Brille & Gerät + No-„Demo“-Prüfung (geschrieben, nicht kompiliert)

### Neue & geänderte Dateien
- `game/Source/Outpost/OutpostQuestUi.h`, `game/Source/Outpost/OutpostQuestUi.cpp`
- `game/Content/Data/quest_ui.json` (Regionen + Soldaten-Beinamen, 3 unbekannte Gebiete mit Polygonen, Bildzuordnungen, EN/DE-Lokalisierung)
- `game/Content/Data/QuestUi/` (7 verkleinerte JPGs aus `origin/main:_bmad-output/interface/questbuch/teile/`: `b-deck.jpg`, `b-halle.jpg`, `b-mauer.jpg`, `b-ruine.jpg`, `k-dunmore.jpg`, `k-garrity.jpg`, `k-tully.jpg`, zusammen **130,7 KiB**)
- `game/Source/Outpost/OutpostHud.cpp`, `game/Content/Data/hud.json` (Kartenfenster-Upgrade, Minimap-Nummern `1..3`, Brille/Gerät in „Linie“, Klick auf Minimap/HUD-Questblock, „Demo“-Wort entfernt -> `"End of chapter one"`)
- `game/Source/Outpost/OutpostMenu.cpp`, `game/Source/Outpost/OutpostInputRouter.h/.cpp` (Questbuch in Escape-Kette, `IsGameplayInputBlocked()` & `OnResetGameplayInput`)
- `game/Source/Outpost/Tests/OutpostQuestUiTests.cpp`

### Umgesetzte Punkte (Block 2)
1. **Jam-Regel „Kein Wort ‚Demo‘ im Spiel“:**
   - Alle Vorkommen von „Demo“ in sichtbaren Texten und Kommentaren entfernt (`hud.json` / `OutpostHud.cpp`: `"End of chapter one — Post Relief stands."` / `"Ende von Kapitel eins — Post Relief steht."`).
   - Neuer automatisierter Test `Outpost.JamRules.NoForbiddenDemoWording` in `OutpostQuestUiTests.cpp`: scannt `hud.json`, `menu.json`, `inventory_ui.json`, `quest_ui.json`, `credits.txt`, `items.json`, `quests.json`, `dialog.json` (Wortgrenzen-Suche inkl. Selbsttest) sowie alle Dateinamen unter `game/Content/` rekursiv auf `"demo"`.
   - Kein weiterer Aufwand am Schlussbildschirm (bleibt kompakt in `OutpostHud.*` bis Auftrag I6).
2. **Questbuch (`L` / Controller `View` halten):**
   - Verschiebbares Slate-Fenster (Position persistent über `UOutpostInventoryUiSubsystem::SaveWindowPosition("questbook", ...)`), ZOrder 36, Reiter *Aktiv* / *Abgeschlossen*.
   - Links Liste: Hauptquests mit voller Goldraute, Nebenquests mit dunkler Raute & hellem Rand, dieselbe Nummer `1..3` wie in HUD, Minimap und Karte.
   - Rechts: Ortsbild (`b-deck`, `b-halle`, `b-mauer`, `b-ruine`), Auftraggeber-Porträt (`k-dunmore`, `k-garrity`, `k-tully`) + max. 3 kurze Sätze, Schritte + Zähler + Alternativ-Hinweis, Belohnung, Verfolgen-Knopf (nennt bei vollem 3er-Limit vorher die unterste Nebenquest über `QueryTrackReplaceCandidate` inkl. Client-Fallback), „Auf Karte zeigen“.
   - Tastatur `L` (oder umbelegt) direkt über `ProcessPreKeyDown`, Controller `View` halten (`0,35 s`) über `UOutpostInputRouter` (`Quests`), Controller `View` kurz öffnet/schließt die Karte (`Map`) — keine Kollision.
3. **Kartenfenster (`M`):**
   - Schmaler Fensterrahmen im Stil der anderen Fenster mit `[X]`-Knopf oben rechts.
   - Rechte Seitenleiste mit Liste der verfolgten Quests (`1..3`, Raute+Zahl, Schritt, Meter, Treppen-Symbol); Klick zentriert Karte direkt auf das Ziel.
   - Auf der Karte: nummerierte Questziele (`1..3`), Suchkreise (`SearchCircle` mit halbtransparentem Kreis + gestricheltem Rand), Ziele auf anderer Ebene am nächsten Übergang (`OutpostQuestUiRules::ResolveTargetForLayer`) mit Treppen-Symbol (`stairs`) und Entfernung bis dorthin, sowie die 3 unbekannten Gebiete (`Gratitude Road`, `Mount Courtesy`, `The Restful Mire`) als gestrichelter Polygon-Umriss mit `"Status: fine"`.
   - Minimap zeigt dieselben nummerierten Rauten (`1..3`); Klick auf Minimap öffnet Karte am Standort, Klick auf eine HUD-Questzeile öffnet Questbuch direkt auf dieser Quest.
4. **Gebietsname (`FOutpostRegionBannerState`):**
   - 3 Sekunden groß im oberen Drittel mit Soldaten-Beinamen klein darunter (`Post Relief` / `home`, `Soft Landing` / `the drop`, `Post Relief · Hall` / `inside`, `Under Relief` / `down below`).
   - Im Kampf (`Inv->IsInCombat()`) zurückgestellt und erst nach Kampfende eingeblendet.
5. **Brille (`N` / Controller Steuerkreuz hoch) & Gerät (`G` / Controller Steuerkreuz runter) in „Linie“:**
   - Links unter der Lebenslinie (`SafeLeft + 228 * S`, `BaseLineY + 40 * S`), nur sichtbar wenn `nachtsicht`, `laterne`, `puppe` oder `funk` angelegt ist (**passive `staubbrille` erscheint nicht**).
   - Zustände: bereit weiß, eingeschaltet gold mit Strich darüber, in Pause blass (`0,30` Alpha) mit Sekunden daneben; Vektor-Icon wechselt je Gerät (`gadget_goggles`, `gadget_lantern`, `gadget_doll`, `gadget_radio`); Controller zeigt D-Pad-Pfeile hoch/runter.
6. **Automatisierte Tests (`OutpostQuestUiTests.cpp`):**
   - `Outpost.QuestUi.ConfigAndAssets` (strikte `quest_ui.json`, echte Dekodierung aller 7 Bilder via `FImageUtils::DecompressImage` + binärer `FMemory::Memcmp`-LFS-Check)
   - `Outpost.QuestUi.RegionBannerAndMapTargets` (3 s + Kampf-Zurückstellung, Punkt/Suchkreis/Treppen-Übergang, Regionen, Client-Fallback)
   - `Outpost.QuestUi.GadgetsVisibilityRules` (`nachtsicht`/`laterne`/`puppe`/`funk` sichtbar, `staubbrille` versteckt)
   - `Outpost.QuestUi.TrackReplaceAndControllerViewSplit` (Max-3-Tausch-Vorschau, Controller View kurz = Karte / lang = Questbuch)
   - `Outpost.JamRules.NoForbiddenDemoWording` (kein „Demo“ in allen sichtbaren Textdateien und Content-Dateinamen)

### Für den Quests-Thread (vollständiges Client-Questbuch im Netz)
`AOutpostQuestState::FindPlayerSummary` liefert auf Remote-Clients derzeit nur `TrackedQuests` (`1..3`). `OutpostQuestUi` fällt auf Remote-Clients dafür bereits sauber auf `TrackedQuests` zurück. Für das vollständige Client-Questbuch (inkl. unverfolgter aktiver & erledigter Quests) fehlen in einem replizierten Array oder Client-RPC pro `FOutpostQuestBookEntry` noch:
- Alle unverfolgten aktiven und alle abgeschlossenen Einträge (`EntryId`, `Category`, `State`, `bIsGroup`, `bAnyOrder`, `bRepeatable`, `TrackSlot`),
- Detailtexte & Bilder (`TitleEn/De`, `OrderHintEn/De`, `GiverEn/De`, `GiverId`, `PlaceNameEn/De`, `PlaceImageId`, `SummaryEn/De`, `RewardEn/De`),
- Alle Schritte (`Steps[]` mit `QuestId`, `StepId`, `LabelEn/De`, `AlternativeHintEn/De`, `bCompleted`, `bActionable`, `ProgressCurrent/Required`, `Targets[]`).

### Verifizierte UE-5.9-Header (Tag `5.9.0-release`)
- `Engine/Source/Runtime/SlateCore/Public/Rendering/DrawElements.h` (`FSlateDrawElement::MakeCustomVerts`, `MakeText`, `MakeBox`)
- `Engine/Source/Runtime/SlateCore/Public/Widgets/SLeafWidget.h` & `SWidget.h` (`OnPaint`, `OnKeyDown`, `OnAnalogValueChanged`, `OnMouseButtonDown/Move/Up`)
- `Engine/Source/Runtime/Slate/Public/Framework/Application/IInputProcessor.h` & `SlateApplication.h`
- `Engine/Source/Runtime/Engine/Public/ImageUtils.h` (`FImageUtils::ImportFileAsTexture2D`, `DecompressImage`)
- `Engine/Source/Runtime/JsonUtilities/Public/JsonObjectConverter.h` (`JsonObjectStringToUStruct`)
- `Engine/Source/Runtime/Core/Public/Internationalization/TextLocalizationManager.h` (`RegisterPolyglotTextData`, `FindTextInLiveTable_Advanced`)
- `Engine/Source/Runtime/Engine/Classes/GameFramework/PlayerController.h` (`SetInputMode`, `SetIgnoreMoveInput`, `SetIgnoreLookInput`, `FlushPressedKeys`)

---

## Korrekturen aus Bau-PC-Testbericht (`jam/bau` `2aeb47e`, Commit `db0d553` vor T1)

1. **`Outpost.Menu.ConfigAssetsAndLocalization` & `Outpost.InventoryUi.ConfigAssetsAndBudget` (Deutsch zeigte Englisch):**
   - Ursache war doppelt: Im Editor-Kontext (`UnrealEditor-Cmd.exe`) schaltet `SetCurrentCulture("de")` allein die `ELocalizedTextSourceCategory::Game`-Polyglot-Tabelle nicht sofort um (`OutpostHudTests` war grün, weil es `EnableGameLocalizationPreview` + `WaitForAsyncTasks()` nutzte); zudem nutzten `OutpostInventoryUi.cpp:280` und `OutpostQuestUi.cpp:159` `RegisterPolyglotTextData(Entries, false)` statt `true`.
   - Behoben in `OutpostSettings.cpp::ApplyLanguageSettings()` (`EnableGameLocalizationPreview` unter `#if WITH_EDITOR && ENABLE_LOC_TESTING` + `WaitForAsyncTasks()` für sofortigen Sprachwechsel im Spiel und Editor), `OutpostInventoryUi.cpp`/`OutpostQuestUi.cpp` (`true`) sowie `OutpostMenuTests.cpp` & `OutpostInventoryUiTests.cpp`.
2. **`Outpost.InventoryUi.ControllerGridAndServerRequests` (4 × 2 vs. 2 × 4):**
   - Kein Produktbug beim Controller-Drehen: `ServerGrantItem` platzierte die 4×2-Maschinenpistole gedreht (`bRotated = true`) in der ersten freien Lücke nach `InitializeLoadout`, sodass `Grab.Begin` korrekt mit 2×4 startete und `ToggleRotate` korrekt auf 4×2 umschaltete. Test prüft nun exakt gegen `Smg->bRotated` und das Invertieren beim Drehen.
3. **`Outpost.InputRouter.ChordsTapHoldSticksAndReset` (Bonus-Fix, Zeile 107):**
   - Radiale Deadzone im Produktionscode war korrekt; der Test hatte `Gamepad_LeftX = 0.05f` aus dem vorherigen Deadzone-Schritt nicht auf `0.0f` zurückgesetzt, bevor `MoveStick X stays zero` geprüft wurde. `HandleAnalogAxis(Gamepad_LeftX, 0.0f)` ergänzt.

---

## Auftrag T1: Ton im ganzen Spiel (geschrieben, nicht kompiliert, auf Basis `8d7fb00` + `db0d553`)

### MetaSound-Prüfung (Auftrag U9 in `_bmad-output/technik/unreal-funktionen.md`)
- **Ergebnis:** Ohne Editor / Bau-PC ist MetaSound (`UMetaSoundSource` / `Metasound`-Plugin) nicht sinnvoll: MetaSound-Graphen verlangen `.uasset`-Dateien bzw. ein zusätzliches Engine-Plugin + Modulabhängigkeit, während unser Projekt ohne binäre Unreal-Assets und ohne neue Pakete baut.
- **Umsetzung:** Einfacher, vollständig in C++ und JSON laufender Weg auf UE-5.9-Bordmitteln (`USoundWaveProcedural`, `UAudioComponent`, `FSoundAttenuationSettings`, `SetLowPassFilterEnabled`/`SetLowPassFilterFrequency`, Game-Thread-Streaming via `GetAvailableAudioByteCount()`). Keine neuen Pakete oder `.uasset`-Dateien.

### Neue & geänderte eigene Dateien
- `game/tools/make_sounds.py`: Reine Python-Standardbibliothek (keine fremden Aufnahmen, kein bezahltes Werkzeug). Erzeugt **119 WAV-Dateien** unter `game/Content/Sounds/T1/` (22050 Hz, 16-bit Mono, **3,20 MiB**; gesamt inkl. aller 15 **bytegenau unveränderten** Original-WAVs unter `Content/Sounds/`: **3,46 MiB**, Budget: 12 MB).
- `game/Content/Data/sounds.json`: Vollständiger Katalog für alle Original-, Gegner-, Treffer-, Welt-, Ambience- und UI-Cues mit Bus (`sfx`/`voices`/`music`/`ui`), Priorität, `neverCut`, Varianten-Pools, Raumklang-Vergleichs-Pool (`spatialCompareFiles` für `rifle`/`pistol`), Falloff, Wand-Dämpfung und EN/DE-Texten für sichtbare Tonzeichen.
- `game/Source/Outpost/OutpostAudio.h`, `game/Source/Outpost/OutpostAudio.cpp`:
  - Voll rückwärtskompatibles `UOutpostAudio::Play(...)` plus `PlayCue`, `PlayUi`, `PlayEnemyTelegraph`, `PlayAttackTelegraph`, `PlayAttackImpact`, `PlayHitFeedback`, `PlayReloadStep`, `PlayPlayerHurtFromDirection`, `SetAmbientZone`, `GetActiveVisualCues`.
  - **Stimmenbegrenzung & Priorität:** `OutpostAudioRules::SelectVoiceToSteal` (Standard 24 Stimmen, CVar `outpost.AudioMaxVoices`), Nahes und Gefährliches geht vor, **eigene Schüsse (`neverCut = true`) werden niemals abgeschnitten**.
  - **Wand-Dämpfung:** Einfacher Einzel-LineTrace (`ECC_Visibility`) -> Lautstärke × `0,48` + Low-Pass-Filter (`1150 Hz`).
  - **Einstellungs-Regler:** Live gekoppelt an `UOutpostSettings` (`Master`, `Sfx`, `Voices`, `Music`, `Ui`), aktualisiert laufende Stimmen & Ambience sofort.
  - **Vorhandene Waffengeräusche unverändert:** `rifle.wav` und `pistol.wav` sind 0 Bytes geändert; optionaler Raumklang-Vergleich per CVar `outpost.AudioSpatialCompare 1` (`T1/rifle_room_01..03.wav`, `T1/pistol_room_01..03.wav`).
  - **5 nahtlose Gebiets-Grundklänge mit 2,5-s-Crossfade:** `swamp`, `courtyard`, `hall`, `lower`, `nest` (automatische Gebietserkennung im Tick + manuell über `SetAmbientZone`).
  - **Wenig-Leben-Puls:** Ruhiger Herzschlag (`low_health_pulse`) unterhalb 35 HP; nahe Weltquellen (`world_clock_tick`, `world_candles_loop`, `world_kitchen_loop`) im Tick.
  - **Sichtbare Tonzeichen (ohne Ton spielbar):** In `OutpostHud.h/.cpp` (links über den Status-Icons, CVar `outpost.AudioVisualCues 1`) mit Richtungs-Pfeil (`^`, `>`, `<`, `v`), Farbband (Rot = Gefahr, Gold = Welt, Weiß = Status) und EN/DE-Text.
- Leise UI-Klänge in `OutpostMenu.cpp` (`ui_click`, `ui_back`), `OutpostInventoryUi.cpp` (`ui_bag_move`, `ui_bag_reject`), `OutpostQuestUi.cpp` (`ui_quest_update`).
- Automatisierte Tests: `game/Source/Outpost/Tests/OutpostAudioTests.cpp` (`Outpost.Audio.CatalogFilesAndBudget`, `Outpost.Audio.VoiceLimitingOcclusionAndSettings`, `Outpost.Audio.AmbientZonesEnemyCuesAndDirections`) sowie `Data/sounds.json` im No-„Demo“-Test (`OutpostQuestUiTests.cpp`).

### Kleine Aufrufe in fremden Dateien (vollständige Liste)
- `game/Source/Outpost/OutpostAttack.cpp`: `ReceiveAttackAnnouncement` ruft `UOutpostAudio::PlayAttackTelegraph(...)` (Spucker gluckst, Schütze lädt durch, Hirte Stabwelle); `PlayImpactFeedback` ruft `UOutpostAudio::PlayAttackImpact(...)`.
- `game/Source/Outpost/OutpostEnemy.cpp`: `OnRep_State` spielt `enemy_shepherd_capsule_break` beim Zerbrechen von `AccessoryPart`, `enemy_shepherd_revive` beim Starten des Belebens (`ReviveTarget`) und `enemy_death` beim Tod; `MulticastAttack_Implementation` ruft `UOutpostAudio::PlayEnemyTelegraph(...)`.
- `game/Source/Outpost/OutpostCharacter.cpp`: Waffenschüsse (`ShowShot`) **unverändert**; Nachlade-Abschluss ruft `PlayReloadStep(this, 2)` (`reload_bolt`); `Shoot` nutzt `PlayHitFeedback(Armor/Flesh/Weakspot, bKill)`; `ClientHurt_Implementation` ruft `PlayPlayerHurtFromDirection(this, LastDamageOrigin)` (mit Angreifer-Richtung).
- `game/Source/Outpost/OutpostEvents.cpp`: `SyncFromReplicatedState` spielt `world_door_open` (Luke), `world_bulldozer` (Räumer) und `world_clock_bell` (Glockenschlag).
- `game/Source/Outpost/OutpostGate.cpp`: `OnRep_Open` spielt `world_door_open` / `world_door_close`.
- `game/Source/Outpost/OutpostLift.cpp`: `StartTripUp` spielt `world_elevator_move`, Ankunft oben spielt `world_elevator_stop`.

### Verifizierte UE-5.9-Audio-Header (Tag `5.9.0-release`)
- `Engine/Source/Runtime/Engine/Classes/Sound/SoundWaveProcedural.h` (`QueueAudio`, `GetAvailableAudioByteCount`, `SetSampleRate`)
- `Engine/Source/Runtime/Engine/Classes/Sound/SoundAttenuation.h` (`FSoundAttenuationSettings`: `bAttenuate`, `bSpatialize`, `AttenuationShape`, `FalloffDistance`)
- `Engine/Source/Runtime/Engine/Classes/Components/AudioComponent.h` (`SetVolumeMultiplier`, `SetLowPassFilterEnabled`, `SetLowPassFilterFrequency`, `IsPlaying`, `Stop`)
- `Engine/Source/Runtime/Core/Public/Internationalization/TextLocalizationManager.h` (`EnableGameLocalizationPreview`, `DisableGameLocalizationPreview`, `WaitForAsyncTasks`, `RegisterPolyglotTextData`)

---

## Korrekturen aus Gesamtstand-Prüfung (`8d7fb00`, 5 Funde — eigener isolierter Commit nach `f0e95df`)

*(Hinweis zur Reihenfolge: Auftrag T1 `f0e95df` war bereits gepusht, als die 5 Funde eintrafen; wegen der Regel zur intakten Commit-Historie stehen die 5 Korrekturen als eigener, sauber isolierter Commit direkt auf `f0e95df` und lassen sich ohne Konflikte auch einzeln per `cherry-pick` vor T1 übernehmen.)*

1. **Schlussbildschirm & Tasche (zentraler Fenster-Stapel für Eingabe & Mauszeiger):**
   - `EOutpostUiLayer` + `FOutpostUiFocusStack` (Prioritätsstufen: `MainOrEscapeMenu [3] > EndingScreen [2] > Questbook / Inventory / WorldMap [1]`) in `OutpostMenu.h/.cpp` ergänzt; `UOutpostMenuSubsystem::PushUiLayer`, `PopUiLayer`, `CanUiLayerReceiveInput` und `SyncTopmostUiFocus()` sind alleiniger Besitzer von `SetInputMode`, `SetShowMouseCursor`, `SetIgnoreMoveInput/LookInput` und `SetKeyboardFocus`.
   - `OutpostInventoryUi.cpp` (`ProcessPreKeyDown` + `UpdateInputMode`), `OutpostQuestUi.cpp` (`ProcessPreKeyDown` + `BindRouterQuestsHoldIfNeeded` + `UpdateInputMode`) und `OutpostHud.cpp` (`ApplyEndingInputLock`, `TriggerEndingScreenForLocalPlayer`, `SetWorldMapOpen`, `BindInputRouterActions`, `OnKeyDown`) sind vollständig angeschlossen.
   - Bei offenem Schlussbildschirm sind `B`, `C`, `F`, `L`, `M` und `Gamepad_DPad_Right` gesperrt; beim Öffnen schließt der Schlussbildschirm offene Gameplay-Fenster; beim Schließen des obersten Fensters erhält das nächste Fenster auf dem Stapel Eingabe und Mauszeiger sauber zurück.
   - Neuer Test: `Outpost.Menu.UiFocusStackPriorityAndRestore` (`OutpostMenuTests.cpp`).
2. **Gespeichertes Ende & Hauptmenü:**
   - Durch den Prioritäts-Stapel (`MainOrEscapeMenu > EndingScreen`) behält das Hauptmenü immer Fokus und Mauszeiger; beim Schließen des Hauptmenüs übernimmt ein darunterliegender Schlussbildschirm Fokus und Zeiger.
   - Zusätzlich prüft `AOutpostHUD::UpdateSnapshot` nun `if (!bEndingSeenForLocalPlayer && !bInMainMenu)`, sodass ein gespeichertes Ende erst nach „Spielen“ eingeblendet wird.
3. **Karten-Übergänge aus echten `graybox.json`-Markern & -Boxen nach Ziel, Ebene und Richtung:**
   - Hardcoded `(-300, -200)` / `(-1800, 1200)` in `OutpostQuestUi.cpp` entfernt.
   - `OutpostQuestUiRules::BuildTransitionsFromGraybox(const UOutpostGrayboxData*, TArray<FOutpostLayerTransition>&)` liest die realen Übergänge aus `graybox.json`:
     - `Outside <-> Hall`: Marker `"Nordtor"` `(-3800, -6200)` sowie die echten Hof-Übergangstore `sperre_osttor` `(2250, 0)` und `sperre_suedtor` `(0, 2250)` (entsprechend der Ebenen-Zuordnung in `ebenen.json`).
     - `Hall -> Outside` (hohes Dachziel `Z >= 1200` wie `H9 Dach`): `Outside().RoofGate` = `sperre_dach` `(1569.78, 1569.78)`.
     - `Hall -> Nest` (Abstieg): Box `bodenplatte_porter` `(-4600, 0)` → Marker `"Schleuse"` `(-5400, 0)`.
     - `Nest -> Hall` / `Nest -> Outside` (Aufzug): `Lift().Path[0]` / `"Aufzug hinter den Eiern"` `(800, 1800)` → `Lift().Path.Last()` / `"Ankunft beim Porter"` `(-4600, 2000)`.
   - `OutpostHud.cpp` cached diese Übergänge einmalig in `CachedLayerTransitions` und übergibt sie an `ResolveTargetForLayer(...)` (inkl. 2-Hop-Routing `Nest -> Outside` über den Aufzug und `Outside -> Nest` über das nächste Hallen-Tor zum Einstieg).
   - Tests in `OutpostQuestUiTests.cpp` auf alle 5 realen Übergangsrichtungen erweitert.
4. **Reentrancy-Crash bei `View` halten (`PendingTapHolds`-Mutation während Iteration):**
   - `FOutpostInputRouterCore::Tick` sammelt fällige `HoldActionId`s zunächst in `TArray<FName, TInlineAllocator<4>> ActionsToFire` und löst sie erst nach der `PendingTapHolds`-Schleife aus; ein `ResetGeneration`-Zähler bricht die Dispatch-Schleife sauber ab, sobald ein Callback `ResetAllInputs()` ausführt.
   - Reentrancy-Test in `OutpostInputRouterTests.cpp` ergänzt.
5. **`M` schließt Karte nicht mehr im selben Tastendruck:**
   - `UOutpostInputRouter::HandlePreKeyDown` liefert `true` zurück (schluckt das `KeyDown`-Event), sobald der Tastendruck gerade ein Overlay geöffnet hat (`IsGameplayInputBlocked()` wurde `true`).
   - `AOutpostHUD::SetWorldMapOpen` speichert `WorldMapToggleFrame = GFrameCounter`, `SOutpostHudWidget::OnKeyDown` ignoriert `InKeyEvent.IsRepeat()` und `GFrameCounter == Hud->GetLastWorldMapToggleFrame()`.
   - Das doppelte `WasInputKeyJustPressed(MapKey)`-Polling in `AOutpostHUD::DrawHUD()` wurde entfernt.
6. **Bau-PC-Test `Outpost.QuestUi.RegionBannerAndMapTargets` (`OutpostQuestUiTests.cpp:141`):**
   - Bestätigt: Beim Freigeben von `PendingZone` am Ende von `Banner.Tick(0.1f, false)` startet das weiche Einblenden bei `Elapsed == 0.f` (`GetAlpha() == 0.f`), was im Spiel gewollt ist. Der Test prüft jetzt `GetAlpha() == 0.f` im Auslöse-Moment, tickt `0.2f` weiter und prüft `GetAlpha() > 0.f` während des Einblendens sowie das Verschwinden nach 3 s.

---

## Dringender Fix `sounds.json` (Commit `ff783a4`) + Auftrag P1: Grafikstufen, Hardware-Schutz, Selbstschutz & Messanzeige (geschrieben, nicht kompiliert)

### Dringender Fix `sounds.json` (`ff783a4`)
- `OutpostAudio.cpp:102` liest `sounds.json` nun mit `bStrictMode = false` (statt `true`), sodass optionale Felder wie `spatialCompareFiles` (nur bei `rifle`/`pistol`) nicht mehr die gesamte Datei verwerfen; Pflichtfelder (`!Cues.IsEmpty()`, `Id`, `Files`) werden explizit geprüft.
- `Outpost.Audio.CatalogFilesAndBudget` (`OutpostAudioTests.cpp`) lädt die echte `Content/Data/sounds.json` und prüft exakt alle 64 Einträge (inkl. 62 Einträgen ohne `spatialCompareFiles`). Alle anderen JSON-Konfigurationen (`menu.json`, `inventory_ui.json`, `quest_ui.json`, `hud.json`) wurden geprüft und haben keine partiellen Optional-Keys.

### Auftrag P1 — Neue & geänderte Dateien
- `game/Content/Data/quality.json`: Vier vollständig datengetriebene Stufen (`Low`, `Medium`, `High`, `Very high`) mit Lumen (aus / vereinfacht+SSR / Software-Lumen / voll), Schatten (`r.Shadow.Virtual.Enable`, `r.ShadowQuality`, `r.Shadow.MaxCSMResolution`), Pflanzen/Kleinkram (`foliage.DensityScale`, `grass.DensityScale`, `foliage.LODDistanceScale`), LOD-Entfernungen (`r.ViewDistanceScale`, `r.SkeletalMeshLODBias`, `r.StaticMeshLODDistanceScale`), Effekten (`sg.EffectsQuality`, `r.EmitterSpawnRateScale`), Nebel (`r.VolumetricFog`, `r.Fog`), innerer Auflösung mit TSR (`r.AntiAliasingMethod=4`, `r.ScreenPercentage` 65/75/85/100 %, `r.TSR.*`), Texturpool, Benchmark-Schwellen, Auto-Scale-Regeln und zweisprachigen Hardware-Hinweisen.
- `game/Source/Outpost/OutpostQuality.h/.cpp` (`UOutpostQualitySubsystem`, `OutpostQualityRules`, `FOutpostAutoScaleController`, `FOutpostPerfMetricsTracker`):
  1. **Vier Stufen:** wendet alle CVars aus `quality.json` mit `ECVF_SetByCode` an (überschreibt Ini/Scalability, lässt Konsolenbefehle `ECVF_SetByConsole` für Bau/Test frei).
  2. **Erster Start (`<= 5 s`, kein schwarzer Bildschirm):** startet sofort auf einer sicheren Stufe, damit das Hauptmenü sofort sichtbar rendert; führt auf dem ersten Viewport-Tick `UGameUserSettings::RunHardwareBenchmark(WorkScale=5)` aus, wählt konservativ `Min(CpuTier, GpuTier)` gekappt durch `MaxSafeTier` und speichert `bHasRunHardwareBenchmark = true`.
  3. **Selbstschutz (`FOutpostAutoScaleController`):** senkt nach 20 s deutlich überschrittener Bildzeit (`> 1,20 × Ziel`) `r.ScreenPercentage` sanft in 5-%-Schritten (bis min. 55 %) und hebt es bei Luft (`< 0,80 × Ziel` für 15 s) schrittweise zurück bis zur Stufen-Basis. **Kampf-Schutz:** Im Kampf wird ein fälliger Schritt vorgemerkt und erst nach Kampfende angewandt (nie sichtbarer Sprung im Gefecht). Abschaltbar über Display → „Dynamische Auflösung“ oder `outpost.AutoScale 0`.
  4. **DX12/SM6-, 6-GB-VRAM-, No-RT- & iGPU-Schutz (UE 5.9 verifiziert):**
     - `DefaultEngine.ini` ergänzt unter `[/Script/WindowsTargetPlatform.WindowsTargetSettings]` `+D3D12TargetedShaderFormats=PCD3D_SM6`, `+D3D12TargetedShaderFormats=PCD3D_SM5`, `+D3D11TargetedShaderFormats=PCD3D_SM5`, sodass UE 5.9 (`WindowsDynamicRHI.cpp:1246, 1271`) bei fehlendem SM6/DX12 ohne Absturz auf DX12 SM5 bzw. DX11 SM5 zurückfällt. Die festen `[SystemSettings]`-Einträge für Lumen/Spiegelungen wurden entfernt.
     - Bei DX11/SM5-Fallback, iGPU (`GRHIDeviceIsIntegrated`), <= 6 GB VRAM (`GRHIGlobals.GpuInfo.DedicatedVideoMemory` / `RHIGetTextureMemoryStats`) oder fehlendem Raytracing (`!GRHISupportsRayTracing`) werden Lumen/VSM/HWRT und `r.Streaming.PoolSize` automatisch sicher begrenzt und ein verständlicher Hinweis (EN/DE) im Hauptmenü & Display-Tab angezeigt.
  5. **Messanzeige & Datei-Export (in Shipping ohne Anzeige):**
     - Konsolenbefehle: `outpost.PerfOverlay 0|1` (nur `#if !UE_BUILD_SHIPPING`), `outpost.PerfDump [Ort]`, `outpost.PerfRecord 0|1`, `outpost.QualityTier 0..3`, `outpost.AutoScale 0|1`, `outpost.Benchmark`.
     - Befehlszeile für Bau & Test: `-OutpostQuality=0..3`, `-OutpostPerfOverlay` (nicht in Shipping), `-OutpostPerfLog`, `-OutpostPerfLocation=<Name>`, `-OutpostNoAutoBench`, `-OutpostNoAutoScale`.
     - Zeigt/speichert (`Saved/Perf/perf_<ort>_tier<N>.json` + `.csv`): Bildzeit Mittel & schlechtestes Prozent (1 %-Low / P99), Anteil Spiel (`GGameThreadTime`), Zeichnen (`GRenderThreadTime`), Grafikkarte (`RHIGetGPUFrameCycles`), RAM & VRAM, Gegnerzahl, aktuelle Stufe & TSR-%.
  6. **Einstellungs-Erklärungen & Wirkungsprüfung:**
     - Jede Einstellungszeile in `menu.json` / `OutpostMenu.cpp` hat jetzt einen klaren 1-Satz-Hinweis (EN + DE), die Qualitätszeile zeigt live den Inhalt der aktiven Stufe.
     - **Untertitel & Untertitelgröße (`bSubtitles`, `SubtitleSize`):** vorher von `OutpostHud.cpp` ignoriert -> jetzt vollständig angeschlossen (abschaltbar + 3 skalierte Schriftgrößen 15/19/25 pt + `bStrongTextOutlines` für verstärkte Textumrisse/Hinterlegung).
     - **Kamerawackeln (`CameraShake`):** doppelte `TAutoConsoleVariable`-Registrierung `outpost.CameraShake` in `OutpostSettings.cpp` entfernt; schreibt direkt in `OutpostCharacter.cpp`s `outpost.CameraShake` (wirkt auf Landung & Schuss-Rückstoß).
     - **Bewegungsunschärfe (`bMotionBlur`):** `ReapplyPostQualityUserOverrides()` setzt `r.MotionBlurQuality` (`0` / `4`) mit `ECVF_SetByCode` immer NACH `UGameUserSettings::ApplyNonResolutionSettings()` und NACH `ApplyQualityTier()`, sodass `BaseScalability.ini` die Nutzerwahl nicht mehr überschreibt.
     - **Farbsehschwäche (`ColorBlindMode`):** `FSlateRHIRenderer::SetColorVisionDeficiencyType` wirkt in UE 5.9 im finalen `FCompositeShader` auf 3D + UI; wird nun beim Menü-Attach erneut angewandt (`ReapplyColorVisionDeficiency`) und im HUD zusätzlich durch hochkontrastige Akzent-/Gefahrenfarben verstärkt.
- `game/Source/Outpost/Outpost.Build.cs`: `"RenderCore"`, `"RHI"` zu `PrivateDependencyModuleNames` ergänzt.
- Tests: `game/Source/Outpost/Tests/OutpostQualityTests.cpp` (5 Tests: 4 Stufen, Hardware-Schutz & Benchmark, Auto-Scale & Kampf-Schutz, Perf-Metriken & Export, Einstellungs-Hinweise & Live-Wiring) + `Data/quality.json` in `Outpost.JamRules.NoForbiddenDemoWording`.

### Verifizierte UE-5.9-Header für P1 (Tag `5.9.0-release`)
- `Engine/Source/Runtime/RHI/Private/Windows/WindowsDynamicRHI.cpp` (DX12 SM6 → DX12 SM5 → DX11 SM5 Fallback)
- `Engine/Source/Runtime/RHI/Public/RHIGlobals.h` (`GRHIAdapterName`, `GRHIGlobals.GpuInfo.DedicatedVideoMemory`, `GRHISupportsRayTracing`, `GRHIDeviceIsIntegrated`)
- `Engine/Source/Runtime/RHI/Public/RHIFeatureLevel.h` (`GMaxRHIFeatureLevel`)
- `Engine/Source/Runtime/RHI/Public/DynamicRHI.h` (`GDynamicRHI`, `RHIGetInterfaceType`, `RHIGetTextureMemoryStats`, `RHIGetGPUFrameCycles`, `GDynamicRHIFailedToInitializeAdvancedPlatform`)
- `Engine/Source/Runtime/RHI/Public/RHIStats.h` (`FTextureMemoryStats`)
- `Engine/Source/Runtime/RenderCore/Public/RenderTimer.h` (`GGameThreadTime`, `GRenderThreadTime`)
- `Engine/Source/Runtime/Core/Public/HAL/IConsoleManager.h` (`ECVF_SetByCode`, `ECVF_SetByGameSetting`, `ECVF_SetBySystemSettingsIni`, `ECVF_SetByConsole`)
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameUserSettings.h` (`RunHardwareBenchmark`, `GetLastCPUBenchmarkResult`, `GetLastGPUBenchmarkResult`)
- `Engine/Source/Runtime/SlateRHIRenderer/Private/SlateRHIRenderer.cpp` (`SetColorVisionDeficiencyType` im finalen `FCompositeShader`)

---

## Auftrag I6: Tod-Anzeigen (I6b), Gespräch (I6a) und Ende mit Abspann (I6c) (geschrieben, nicht kompiliert)

### I6b — Anzeigen zum Tod (`ebb2ad5`)
- **Dateien:** `game/Content/Data/death_ui.json`, `game/Source/Outpost/OutpostDeathUi.{h,cpp}`, `game/Source/Outpost/Tests/OutpostDeathUiTests.cpp`.
- **Schnittstelle für Programmierung (`jam/spiel`):**
  - Reine Zustandsübergabe über `UOutpostDeathUiSubsystem::Get(WorldContext)->SetState(FOutpostDeathUiState)` / `ClearState()`.
  - Phasen (`EOutpostDeathUiPhase`): `None`, `Downed`, `DroneFlight`, `SerumInject`, `RevivedProtection`.
  - Datenfelder: `KillingHit`, `PriorHits` (bis 2 Vortreffer), `CounterTipOverrideEn/De` (sonst automatischer 1-Satz-Gegentipp aus `death_ui.json`), `SafePointNameEn/De`, `DistanceToBodyMeters`, `bDroneInSerumRange`, `bLandingOffsetActive` (bis 10 m daneben), `bAutopilotActive`, `SerumHoldProgress` (`0..1`), `SerumInjectProgress` (`0..1`), `BodyScreenPosNorm`, `bAllyComingToRevive`/`AllyName`/`AllyReviveProgress`, `bWaitingAtBossEntrance`, `bSquadWipedAtBoss`, `ProtectionSecondsRemaining` (`3..0`).
  - Rückmeldungen (Delegates): `OnRequestSendDrone` (`E` / `A` / Klick), `OnRequestToggleAutopilot` (`T` / `Y` / Klick), `OnSerumHoldChanged(bool)` (`E` / `A` halten).
- **Farbregel:** Kein Blut, Flüssigkeiten sind nie rot; das Serum ist warmes Bernstein (`IsAmberFluidColorSafe` im Test geprüft).
- **Neue Controller-Standardtasten (aus `auftrag-i6.md`):** `Sprint = L3` (`Gamepad_LeftThumbstick`), `Crouch = R3` (`Gamepad_RightThumbstick`), `Ability9 = LB + R3` in `menu.json` und `OutpostSettings.cpp`.

### I6a — Gespräch (`7d129d0`)
- **Dateien:** `game/Content/Data/conversation_ui.json`, `game/Source/Outpost/OutpostConversationUi.{h,cpp}`, `game/Source/Outpost/Tests/OutpostConversationUiTests.cpp`.
- **Schnittstelle (`UOutpostConversationSubsystem`):**
  - `StartConversation(FOutpostConversationScene)` für Hauptszenen an sicheren Orten (`OutpostConversationRules::ShouldUseCinematicConversation` schließt Nest, Funk und Kampfrufe aus — diese bleiben HUD-Untertitel).
  - `IsPlayerProtectedInConversation()` + `OnProtectionChanged(bool)` für Unverwundbarkeit während der Szene; Welt läuft weiter, jeder Spieler sieht die Szene für sich.
  - Kamera wechselt weich auf den aktiven Sprecher (Oberkörper-Rahmung bis U4-Köpfe vorliegen; harter Schnitt bei reduzierter Bewegung).
  - **Auto** (Stimmen-/Textdauer + `0,5 s`, hält bei Antworten an), **Skip** (springt bis nächste Wahl/Ende, loggt alle übersprungenen Zeilen und feuert `OnLineCompleted(LineId, true)` für alle Questfolgen), scrollbarer **Log**, Auswahl rechts mit Taste links davor, **H2-14 Spare-Gesten** (`BuildH214SpareGestures`: `Nod` / `Shake your head`).
  - **Controller:** `A` weiter/bestätigen, `Y` Auto, `X` Skip, `View` Log, `B` schließen/beenden.
  - **Kein Hängenbleiben:** `AbortConversation` greift automatisch bei Trennung (`UOutpostSessionSubsystem`), Tod des Spielers, Weggehen (`> 750 cm`) und Weltwechsel (`OnWorldBeginTearDown`).

### I6c — Ende mit Live-Dachszene, Titel & Abspann
- **Dateien:** `game/Content/Data/ending_ui.json`, `game/Source/Outpost/OutpostEndingUi.{h,cpp}`, `game/Source/Outpost/Tests/OutpostEndingUiTests.cpp`; angebunden an `AOutpostHUD::TriggerEndingScreenForLocalPlayer` und `UOutpostMenuSubsystem`.
- **Daten aus `origin/jam/welt 28cf390` (`ende.json` / `dach.md`):**
  - `cast`-Aufstellung (6 Figuren auf `Z = 2400`), `cameraPathCm` und alle 6 Kamera-Ansichten (`shoulder`, `rail`, `Forbearance`, `DeepKindness`, `SafeArrival`, `wide` mit exakten `eyeCm`, `aimCm`, `hfov`; bei reduzierter Bewegung direkter Schnitt auf `wide`).
  - Schalter in fester Reihenfolge nach `H9-11`: `h9_forbearance` → `h9_deep_kindness` → `h9_safe_arrival`; danach die 3 Anflugringe `M_H9_Ring1..3` + Lichter `Anflugring1..3` versetzt um `0,0 s`, `0,38 s`, `0,76 s`. Aktivierte Ziele bleiben sichtbar (`RestoreActivatedHorizonTargets()`).
  - Delegates für 3D-Welt/Quests: `OnHorizonSwitchActivated(FName)`, `OnApproachRingActivated(int32, FName, FName)`, `OnKeepPlayingChosen()`; zusätzlich automatisches Einblenden passend getaggter/benannter Level-Aktoren & `MID`-Emission auf `M_H9_Ring1..3`.
- **Ablauf:** Live-Dachszene ab `H9-07` (Fernziele streng nach `H9-11` und vor `H9-12`, Titel erst nach `H9-14` bzw. dem einzigen 90-s-Sicherheitsnetz im Questcode) → Titelkarte (~7 s) mit **„DOWN COMES HEAVEN“**, **„Posts gone quiet“** von `412` auf `411` und **„End of chapter one“** (kein Wort „Demo“) → Abspann (~42 s, links 6 Spielbilder mit echten Fallback-Bildern bis Bau & Test die 6 Aufnahmen unter `Content/Data/Ending/` liefert, rechts live geparst aus `credits.txt` mit Wortumbruch; Leertaste/`A` halten beschleunigt, `Esc`/`B` überspringt, bei reduzierter Bewegung manuelles Scrollen) → Schlussbildschirm **„Thank you for playing.“** mit **Keep playing**, **Credits**, **Main menu**.
- Alle neuen JSON-Dateien (`quality.json`, `death_ui.json`, `conversation_ui.json`, `ending_ui.json`) sind in `Outpost.JamRules.NoForbiddenDemoWording` aufgenommen.

---

## Gegenprüfung `0f7e151` — Alle 14 Funde behoben (Basis: `origin/jam/spiel 2c38b8b` + `origin/jam/quests 032a489`, geschrieben, nicht kompiliert)

| Nr. | Block | Commit | Status | Umsetzung |
| --- | --- | --- | --- | --- |
| 1 | A1 | `835c40b` | **behoben** | `UOutpostConversationSubsystem::TrySyncFromDialogChannel` verbindet I6a live mit dem persönlichen Dialogkanal (`UOutpostDialogSubsystem`) des lokalen Spielers (inkl. Pause/Skip auf dem Server via `SkipCurrentLineForPlayer` / `AOutpostCharacter::ServerSkipDialog`). `ApplyDamageProtectionToLocalPlayer` setzt `AOutpostCharacter::bConversationProtected` (per `ServerSetConversationProtected` RPC) und blockiert Schaden in `TakeDamage` sowie `ServerBitten_Implementation`. Neuer Paritäts- & Schutz-Test in `OutpostConversationUiTests.cpp` vergleicht echten Questfortschritt bei Zuhören vs. Überspringen. |
| 2 | A2 | `4f494df` | **behoben** | `UOutpostEndingSubsystem::SyncLiveDialogAndQuest` startet die Live-Dachszene bereits bei **`H9-07`** (nicht erst nach `H9-14`), stellt `Spare` und alle 5 NPCs aus `Config.Cast` auf dem Dach (`Z = 2400`, `Yaw` → `EndYaw = 90°` nach `H9-11`) auf, zündet die 3 Fernziele + 3 Ringe streng **nach `H9-11` und vor `H9-12`** (pausiert den Dialogkanal bis alle 3 leuchten), zeigt die Dach-Untertitel im Ending-Widget und wechselt erst nach autoritativem Abschluss (`H9-14` / `bShouldShowEnding`) auf die Titelkarte; beim Schließen wird `MarkEndingSeenForPlayer` gesetzt. Live-Integrationstest in `OutpostEndingUiTests.cpp`. |
| 3 | A3 | `4f494df` | **behoben** | Konkurrierende 5-s-/23-s-/90-s-Timer aus `FOutpostEndingSequencer::Tick` entfernt; das 90-Sekunden-Sicherheitsnetz in `UOutpostQuestSubsystem::Tick` (`OutpostQuest.cpp:6043`) ist jetzt die einzige maßgebliche Stelle. |
| 4 | A4 | Merge `2c38b8b` + `7ac11e4` | **behoben / verifiziert** | `OutpostRescue.{h,cpp}` & `OutpostCharacter.cpp` (`2c38b8b`) sind in `jam/menue` zusammengeführt und bedienen `UOutpostDeathUiSubsystem::SetState`, `ClearState`, `OnRequestSendDrone`, `OnRequestToggleAutopilot` und `OnSerumHoldChanged` exakt 1:1 ohne Duplikate; Aufräumen & Schutz-Timer über Punkt 8 abgesichert. |
| 5 | B | `7ac11e4` | **behoben** | `UOutpostInputRouter::IsGameplayInputBlocked()` und `AOutpostHUD` (`Snapshot.bHideCombatHud`, inkl. Scope-/Visier-Overlay in `DrawHUD`) leiten Eingabesperre und HUD-Ausblendung zentral aus `UOutpostMenuSubsystem::GetTopUiLayer()` ab (`Dialogue`, `EndingScreen`, `DeathScreen`, `MainOrEscapeMenu`). |
| 6 | B | `7ac11e4` | **behoben** | `AOutpostHUD::UpdateSnapshot` liest Untertitel streng nach `LocalPlayerKey` (`GetCurrentSubtitleForPlayer` + repliziertes `LocalSummary.ActiveDialog`); der globale `QuestState->GetDialogState()`-Fallback greift nur noch für geteilte Kampfrufe (`Priority <= PriorityCallout`). |
| 7 | B | `835c40b` | **behoben** | Toter oder zerstörter Sprecher/Anker-Aktor beendet ein laufendes Gespräch im `Tick` sofort sauber über `AbortConversation`, hebt die Dialogpause und den Schadensschutz auf und gibt die Eingabe frei. Mit Test in `OutpostConversationUiTests.cpp`. |
| 8 | B | `7ac11e4` | **behoben** | `UOutpostDeathUiSubsystem` abonniert `FWorldDelegates::OnWorldBeginTearDown` (räumt Todesbild/Widget/Layer bei Weltwechsel ab) und normalisiert `RevivedProtection` mit `<= 0,01 s` sofort auf `None` (kein Hängenbleiben bei „Safe for 1“). Mit Regressionstests in `OutpostDeathUiTests.cpp`. |
| 9 | B | `7ac11e4` | **behoben** | `FOutpostEndingSequencer::Reset()` und `StartRoofScene()` leeren `ActivatedSwitches`, `ActivatedRings`, `bH911Passed`, `TimeSinceH911` und `SafeArrivalActivatedAt`, sodass Fernlichter und Anflugringe auch beim zweiten Durchlauf vollständig auslösen. Mit Test in `OutpostEndingUiTests.cpp`. |
| 10 | B | `7ac11e4` | **behoben** | `OutpostEndingUiRules::BuildCreditsRowsFromText` parst `credits.txt` über `OutpostMenuRules::ParseCreditsText` (keine `#`-Kommentare mehr) und bricht jede Zeile über `WrapTextToWidth` + `FSlateFontMeasure` auf `ListW` um (`UpdateMeasuredCreditsHeight` passt die Gesamthöhe an), sodass alle Pflicht-Lizenzhinweise vollständig lesbar bleiben. Mit Test in `OutpostEndingUiTests.cpp`. |
| 11 | B | `7ac11e4` | **behoben** | Alle 6 `creditSlides` in `game/Content/Data/ending_ui.json` verweisen als Fallback auf real vorhandene Bilder (`Data/QuestUi/b-deck.jpg`, `b-mauer.jpg`, `b-ruine.jpg`, `b-halle.jpg`, `b-ruine.jpg`, `Data/Menu/bg_main.jpg`); `OutpostEndingUiTests.cpp` prüft Existenz und echte Dekodierung per `FImageUtils::DecompressImage`. |
| 12 | C | `f47b7b1` | **behoben** | `FOutpostSettingsData::bHasUserChosenQuality` + `UOutpostSettings::WasLoadedFromDisk()` + `ApplyBenchmarkChosenQuality()` + `UOutpostQualitySubsystem::MarkUserChosenQuality()`: der Erststart-Benchmark überschreibt weder eine geladene Einstellung noch eine manuelle Spielerwahl (außer bei explizitem `outpost.Benchmark`). Mit Test in `OutpostQualityTests.cpp`. |
| 13 | C | `f47b7b1` | **behoben** | `UOutpostSettings::ApplyDisplayToGameUserSettings` merkt sich `LastAppliedQualityLevel` und `bLastAppliedAutoScale` und ruft `ApplyQualityTier` / `SetAutoScaleEnabled` nur noch bei tatsächlicher Änderung dieser beiden Felder auf — Lautstärke-, Sprach-, HUD- oder Tastenänderungen lassen den aktiven Ruckelschutz unberührt. Mit Test in `OutpostQualityTests.cpp`. |
| 14 | C | `f47b7b1` | **behoben** | `FOutpostAutoScaleController::Update` kappt `OverTargetSeconds` auf `SustainOverSeconds`, baut `OverTargetSeconds` bei Erholung (`FrameTimeMs < UnderLimitMs`) auch bei `MaxPct` während des Kampfes ab und löscht einen vorgemerkten `PendingCombatStep` nach Erholung (bzw. bei gegenteiligem Frame-Spike) vollständig. Mit Test in `OutpostQualityTests.cpp`. |








---

## Auftrag M1: Lückenprüfung Oberfläche für den Spielkern (Basis: `origin/jam/spiel a736475`, geschrieben, nicht kompiliert)

Vollständige Bestandsaufnahme in `_bmad-output/technik/oberflaeche-kernliste.md` (`23971ce`). Charakter-Editor und „Edit interface“ bleiben als **wartet auf den User** ungebaut. Alle für den Spielkern relevanten Lücken wurden in vier getrennten Gruppen geschlossen:

1. **Gruppe 1 — Spielkern-HUD (`9393d7f`):** Top-Center-Boss-Leiste (H2 The Porter, H8 Brood Mother) mit Phase und heller Papierkarte für angekündigte Boss-Angriffe (`OutpostHud.*`, `hud.json`); H7 Wellen-Anzeige aus `AOutpostQuestState::GetWaveState()`; Live-Benutzen-Hinweise für Leitern (`CanMountNearbyLadder`/`IsClimbing`) und Nachschubkisten (`SupplyCrates`); Live-Gerätewechsel (Tastatur/Maus ↔ Controller) aus `UOutpostInputRouter` an alle UI-Subsysteme inkl. Brille/Gerät-Gamepad-Tasten.
2. **Gruppe 2 — Erste Minuten eines neuen Spielers (`f2b4efe`):** `FOutpostOnboardingHintController` + abschaltbare Option „Steuerungshinweise“ (`bShowControlHints`, persistierte `SeenControlHintIds` in `OutpostSettings.*` / `menu.json`) für alle 9 Einstiegsmomente (`Move`, `Pickup`, `Aim`, `Dodge`, `SwapWeapon`, `Repair`, `Ladder`, `SupplyCrate`, `Serum` in `OutpostDeathUi.cpp`) — jeweils einmalig, 1 Zeile, mit Taste des gerade benutzten Geräts, ohne Textfenster und ohne Pause.
3. **Gruppe 3 — Controller & `1280 × 720` (`68aa30d`):** Vollständige Controller-Bedienung inkl. Analog-Sticks für Weltkarte (Linker Stick schwenkt, `Y` zentriert, `X` Zoomstufen, `LB`/`RB`/`A` Questziele), Gespräch (Antworten/Log), Ende/Abspann (Schlussknöpfe & manuelles Scrollen) und Questbuch (`View` schließen + rechter Stick); lesbare 720p-Schrift-Mindestgrößen (`>= 10,5–12 pt`) in allen 7 Slate-Bildschirmen + `1280 × 720` in den Layout-Tests (`OutpostHudTests.cpp`, `OutpostMenuTests.cpp`).
4. **Gruppe 4 — Sprachreinheit EN ↔ DE & Gesamt-Test (`9e23d8e`):** Zweisprachige UI-Namensauflösung gegen Sprachlecks aus `weapons.json`/`enemies.json`/`bosses.json` (`OutpostHud`, `OutpostDeathUi`, `OutpostInventoryUi`, `OutpostConversationUi`), Entfernen hardcodierter Texte + automatischer Gesamt-Test `Outpost.JamRules.AllTextFilesCleanLocalizationAndNoDemo` über alle `.json`- und `.txt`-Dateien unter `game/Content/Data/`.

---

## Gegenprüfung vierter gemeinsamer Stand (`origin/jam/spiel a736475`, geschrieben, nicht kompiliert)

Alle drei Funde auf `jam/menue` behoben, jeweils mit Test, der gegen `a736475` rot gewesen wäre; `OutpostQuest.cpp` als minimaler eigener 1-Zeilen-Commit abgetrennt:

| Nr. | Commit | Status | Umsetzung & Test |
| --- | --- | --- | --- |
| 1 | `fc72d13`, `e67ae83` (`OutpostQuest.cpp` allein), `854d35e` | **behoben** | **Im Hauptmenü allein sterben / vorzeitiges Laden:** `OutpostMenuRules::ShouldPauseSimulationInMenu` + `UOutpostMenuSubsystem::IsSoloMainMenuSimulationHeld` + `SyncSoloMainMenuSimulationPause` + `IsTickableWhenPaused() = true` (RealDt-Fallback für Marken & Videodialog). In `NM_Standalone` wird die Simulation sofort beim Weltstart/Login, im Hauptmenü und in `UOutpostSessionSubsystem::QuitToMenu()` pausiert und erst bei `StartLocalOfflineSession()` / Verlassen des Hauptmenüs wieder freigegeben. Auf Dedicated-/Listen-Server und Clients bleibt die Simulation strikt unpausiert. `UOutpostQuestSubsystem::IsSoloMainMenuActive()` (`OutpostQuest.cpp:2183`, eigener Commit `e67ae83`) fragt `IsSoloMainMenuSimulationHeld(World)` ab, sodass Laden/Gegner schon vor dem ersten Menü-Tick zurückgehalten werden. Test: `Outpost.Menu.SoloMainMenuHaltsSimulationAndDefersLoad` (`OutpostMenuTests.cpp`). Verifizierte UE-5.9-Quellen (`5.9.0-release`): `Engine/Source/Runtime/Engine/Public/Tickable.h:172`, `Engine/Source/Runtime/Engine/Private/GameplayStatics.cpp:572`, `Engine/Source/Runtime/Engine/Private/PlayerController.cpp:1937`. |
| 2 | `7819a6a` | **behoben** | **Ende abkürzbar (Esc/B ab `H9-07`):** `FOutpostEndingSequencer::SkipCurrentPhase` springt in `RoofScene` nicht mehr vor `bEndingUnlocked` zur `TitleCard`. `UOutpostEndingSubsystem::SkipCurrentPhase` leitet Esc/B während `RoofScene` strikt über das Dialogsystem (`UOutpostQuestControllerComponent::RequestSkipDialog` bzw. `UOutpostDialogSubsystem::SkipCurrentLineForPlayer`) weiter; während der Horizontlicht-Pause nach `H9-11` werden nur die restlichen Lichter/Ringe fertig geschaltet und `H9-12` fortgesetzt. Die Titelkarte beginnt weiterhin ausschließlich nach autoritativem `bShouldShowEnding`. Tests: `Outpost.Ending.RoofHorizonRingsCreditsAndSkip` & `Outpost.Ending.LiveH907CastHorizonBeforeH912` (`OutpostEndingUiTests.cpp`). |
| 3 | `0bfbd45` | **behoben** | **Untertitel sperren die Steuerung (`SceneMode`):** `OutpostConversationRules::ShouldUseCinematicConversation` und `UOutpostConversationSubsystem::TrySyncFromDialogChannel` prüfen jetzt strikt `SceneMode == EOutpostDialogSceneMode::SafeConversation` (auf `NM_Client` mit Fallback auf `UOutpostDialogData::FindLineById`) sowie beim Nachziehen aus der `Pending`-Warteschlange. Reine Untertitel wie der H1-Gesang (`Dialog.H1.Chant` / `H1-01`) und `H7-04` (`Dialog.H7.Stage1`) bleiben reine HUD-Untertitel und sperren niemals die Steuerung. Test: `Outpost.Conversation.SubtitleOnlyNeverLocksControls` (`OutpostConversationUiTests.cpp`). |

---

## Auftrag S1: Einspurige Militärstraße & fahrender Truck (Basis: `origin/jam/spiel 34cff39` / 5. Stand `28441c8`, geschrieben, nicht kompiliert)

Neue Dateien ohne Überschneidung mit anderen Branches:
- `game/Source/Outpost/OutpostTraffic.h` (Formate `Zufahrt.json` + `World/core.json -> outlook.vehicle` oben dokumentiert)
- `game/Source/Outpost/OutpostTraffic.cpp`
- `game/Content/Data/traffic.json` (Zeitplan + Fallback im exakten `Zufahrt.json`- und `outlook.vehicle`-Format, bis `plant_install.py`/`core_install.py` auf dem Bau-PC laufen)
- `game/Source/Outpost/Tests/OutpostTrafficTests.cpp`

Umsetzung nach `_bmad-output/technik/auftrag-trucks.md`, `jam/welt 668e8f3` (`outlook/szene.json`, `kern-einbau.md`), `jam/pflanzen c6d927a` (`Zufahrt.json`, `zufahrt.md`) und Muster `OutpostAmbientDrones` (`87f8216`):
- **Fahrspur (`Content/Data/Plants/Zufahrt.json -> route`):** Liest `route.samples` (293 Punkte mit `cm`, `yaw`, `pitch`, `gear` `+1/−1`, `holdS`), `stops`, `widthCm` (400), `truckCm` (`[905, 304, 361]`), `turn` (`radiusCm = 740`), `spawnIntervalS` (240) und `previewOnlyIndices` (`[77..83]`) samt zugehöriger 2 Vorschau-Lichter (`PreviewOnlyLightIndices`). **Einspurig:** `HardMaxConcurrentTrucks = 1`, Abfahrt alle 240 s nur wenn die Strecke frei ist.
- **Anschluss für `OutpostScene` (Bau und Test beim Laden von `Zufahrt.json`):** Sobald `UOutpostTrafficSubsystem::IsTrafficEnabled()` aktiv ist, beim Einlesen der `Zufahrt.json`-Instanzen und -Lichter `OutpostTrafficRules::ShouldSkipPreviewInstance(Route, InstanceIndex)` bzw. `OutpostTrafficRules::ShouldSkipPreviewLightByOwner(Route, LightOwnerIndex)` prüfen, damit die 7 Einträge aus `route.previewOnlyIndices` und deren 2 Lichter entfallen.
- **Fahrzeug (`Content/Data/World/core.json -> outlook.vehicle`):** Liest `SM_Outlook_Lastwagen` und 6× `SM_Outlook_Rad` (`/Game/World/Meshes/<Name>.<Name>`, Fallback `OutpostShapes`), 6 Räder (`radiusCm = 74,3`, Vorderachse bis `±35°` Ackermann), `SteerNode.Yaw = wheel.yaw + steerDeg` (ohne negative Skalierung), `SpinNode.Pitch = (Radweg / radiusCm) × 180/π × spinSign`, Rückwärtsfahrt (`gear == -1` und 20-s-Ausweichrückwärts) zählt den Weg negativ. `lights`: 2 echte Scheinwerfer (`USpotLightComponent`, Fernschatten `> 32 m` und Low/Medium aus) + 2 rote Rücklichter (`UPointLightComponent`, ohne Schatten, nur nah bis `maxDrawCm = 2160 cm`). `seats.driver` / `seats.passenger` eingelesen; Scheiben dunkel, keine Fahrerfigur.
- **Serverzeit, Replikation & Sicherheit:** `AOutpostTrafficRelay` repliziert nur `FOutpostTrafficPlanSnapshot` (Serverzeit-Fahrplan + Abweichungen durch Anhalten, Hupe, Rückwärtsfahrt, Kampf-Rückzug). Nur in Phase `EOutpostCourtyardState::Fertig` (vorher 0 Trucks); 6-m-Sicherheitsstopp vor Spielern/Begleitern/Bewohnern in Fahrtrichtung mit einmaliger Hupe und langsamer Rückwärtsfahrt nach 20 s (falls Gegenrichtung frei, sonst Weiterwarten); begehbare Ladefläche (`CargoBedCollider`) ohne Schaden/Schieben; bei Kampf am Nordtor kein neuer Truck und Rückzug ankommender Trucks außerhalb der Kampfzone; Gegner ignorieren Trucks (`RescueDroneTag` + `TrafficTruckTag`), 0 Schaden, Kugeln prallen ab (`OUTPOST_WEAPON_TRACE = ECR_Block`); fehlende/ungültige Dateien loggen eine Warnung und laufen ohne Verkehr weiter.
- **Tests (`OutpostTrafficTests.cpp`):** `Outpost.Traffic.ConfigZufahrtOutlookVehicleAndRules`, `Outpost.Traffic.TwoClientsSyncLateJoinAndPhaseGate`, `Outpost.Traffic.ObstacleStopHornReverseGateCombatAndMissingFiles`.
- **Geprüfte UE-5.9-Quellen (`5.9.0-release`):** `Components/SpotLightComponent.h:31-34`, `Components/LocalLightComponent.h:29,54,58`, `Components/LightComponentBase.h:59,147`, `Components/LightComponent.h:60-66,290,296,300,376,379`, `Components/PointLightComponent.h:46,72`.

---

## Gegenprüfung fünfter gemeinsamer Stand (`28441c8`, 2 Funde + Compiler-Prüfung, geschrieben, nicht kompiliert)

1. **Profil und Ausrüstung erst nach „Spielen“, Patience-Freischaltung vor erstem Magazin-Clamp** (`ad8c354` allein für `OutpostCharacter.cpp`, `238bdcb` für Save/GameMode/Quest/Test):
   - `OutpostCharacter.cpp` (`ad8c354`): `SyncAmmoWithInventory()` klemmt/überschreibt eine gespeicherte `patience`-Instanz nie gegen das 30er-Karabiner-Limit, solange `!bPatienceUnlocked`; `SetPatienceUnlocked(true)` lädt bei Übergang `false -> true` die unversehrte Inventar-Munition unter dem echten 75er-Limit.
   - `OutpostSave.{h,cpp}`: `LoadProfile(Offline)` aus `Initialize()` entfernt (`HasLoadedAnyProfile()` ergänzt); Profil wird erst nach „Spielen“/Online-Verbindung geladen.
   - `OutpostGameMode.{h,cpp}`: `InitializeStandalonePlayerLoadoutIfReady()` hält Solo-Ausrüstung zurück, solange das Solo-Hauptmenü aktiv ist; bei MP-Auth (`RegisterAuthenticatedPlayer`) läuft `QuestSys->RegisterOrRestorePlayer` vor `Inv->InitializeLoadout` und nach Pawn-Spawn `SyncPlayerWeaponUnlocks()`.
   - `OutpostQuest.{h,cpp}`: `LoadPlayerProgressFromSaveSubsystem` ruft `SyncCharacterQuestBuffs()` sofort auf; beim Verlassen von `bPausedForSoloMainMenu` in `Tick()` werden zuerst Quests + `Player.Weapon.Patience` wiederhergestellt, danach das zurückgehaltene Solo-Inventar initialisiert und nochmals synchronisiert.
   - **Test:** `Outpost.Save.PatienceAmmoPreservedAfterDeferredMenuLoad` in `OutpostPatienceSaveTests.cpp` (prüft kein Vorab-Laden im Menü sowie Speichern + Neuladen mit `75/600`, halbem Magazin `38/600` und leerer Reserve `75/0`).
2. **Leiter und E im HUD** (`e74fe34`):
   - `OutpostHud.{h,cpp}`: `OutpostHudLayout::ResolveInteractPromptKind` richtet die HUD-Reihenfolge exakt an `OutpostQuestController.cpp:94-100` aus (`IsClimbing` → `CanMountNearbyLadder` → Questaktion → Nachschubkiste). Test in `OutpostHudTests.cpp`.
3. **Compiler-ähnliche Prüfung eigener Dateien:**
   - Geprüft: alle Funktionssignaturen, Parameterzahlen/-arten, Enums, Struct-Felder, Zugriffsspezifizierer (`public`/`private`), `FMath`-Typen und `#include`-Vollständigkeit.
   - Dabei behoben: `OutpostPatienceSaveTests.cpp` (`SetSuppressTravelAndExitForTests` → `ConfigureForTests(TEXT(""), true)`) und explizite `#include "CollisionQueryParams.h"` + `"Engine/DamageEvents.h"` in `OutpostTraffic.cpp`.
   - Nicht angefasst (wie vorgegeben, da Programmierung auf `jam/spiel` behebt): `OutpostConversationUi.cpp:522` (Hinweis: zwei Zeilen darunter in Zeile 524 steht ebenfalls `Owner->MoveChoiceSelection(Dir)` statt `Owner->HandleNavigateChoice(Dir)`) und `OutpostMenuTests.cpp:850`.
   - **Geprüfte UE-5.9-Quellen (`5.9.0-release`):** `GameModeBase.cpp:1002-1037`, `Pawn.h:185`, `Misc/AutomationTest.h:2125-2578`.
