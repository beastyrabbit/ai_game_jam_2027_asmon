# UE 5.9 Packen, Oodle-RDO und Einsparpotenziale (Vorbereitung, Stand 2027-01-02)

> **Status:** Reine Bestandsaufnahme aus den installierten UE-5.9-Konfigurations- und Quellcodedateien (`BaseEngine.ini`, `BaseGame.ini`, `BaseWindowsEngine.ini`, `TextureEncodingSettings.h`, `TextureEncodingSettingsPrivate.h`) sowie dem aktuellen Projektstand (`Outpost.uproject`, `DefaultEngine.ini`, `DefaultGame.ini`). **Noch nichts abgeschaltet oder umgestellt.** Alle Änderungen erfolgen erst nach Messung und Freigabe durch Main.

---

## 1. Oodle-Texturkompression mit RDO (UE 5.9)

In UE 5.9 ist `TextureFormatOodle` bereits als Textur-Encoder aktiv (`BaseEngine.ini:3748`), **RDO (Rate-Distortion Optimization) ist jedoch standardmäßig ausgeschaltet** (`BaseEngine.ini:3762`: `bFinalUsesRDO=false`).

### Funktionsweise
Oodle RDO optimiert beim Kochen die BC1–BC7-Blöcke so, dass die nachgeschaltete verlustfreie Paketkompression (Oodle Kraken/Leviathan im `.ucas`/`.pak` bzw. Deflate im `.zip`) deutlich besser greift. Der GPU-VRAM-Verbrauch und die Laufzeit-Performance ändern sich dabei nicht.

### Exakte UE-5.9-Einstellungen (`game/Config/DefaultEngine.ini`)

Verifiziert in `Engine/Config/BaseEngine.ini:3750–3770` und `Engine/Source/Runtime/Engine/Private/TextureEncodingSettingsPrivate.h`:

```ini
[/Script/Engine.TextureEncodingProjectSettings]
; Standard in UE 5.9 BaseEngine.ini: bFinalUsesRDO=false, FinalRDOLambda=30, FinalEffortLevel=Normal
bFinalUsesRDO=true
; 1 (hoechste Qualitaet / geringste Abweichung) .. 100 (kleinste Datei).
; UE-Standard bei Aktivierung: 30. Fuer hohe Materialqualitaet / Nahaufnahmen testen: 20 und 30.
FinalRDOLambda=20
; Low (10) | Normal (20, Default) | High (30, mehr Kochzeit, bessere Qualitaet/Groesse)
FinalEffortLevel=High
; Desktop/Windows zwingend Disabled! (Laut UE-5.9-Header vergroessert 256KB/64KB Desktop-Dateien leicht;
; UniversalTiling hilft nur Konsolen mit offengelegtem Textur-Tiling.)
FinalUniversalTiling=Disabled
CookUsesSpeed=Final
```

Optional globaler Multiplikator unter `[TextureFormatOodleSettings]` (`BaseEngine.ini:3759`, Default `1.000000`):
- `GlobalLambdaMultiplier=1.000000`

### Feinsteuerung pro Textur / LODGroup (`LossyCompressionAmount`)
Falls RDO bei sensiblen Karten (z. B. Gesichtshaut, feine Normalen, Masken) sichtbare Artefakte erzeugt, überschreibt `LossyCompressionAmount` je Textur oder `TextureLODGroup` den Projekt-Lambda-Wert (`TextureEncodingSettingsPrivate.h:42–51`):

| `LossyCompressionAmount` | Effektives Oodle-RDO-Lambda | Nutzungsempfehlung |
| --- | ---: | --- |
| `None` | RDO aus | Sensible Masken (z. B. `FinishMask`, `CT`, exakte Normalen) |
| `Lowest` | 1 | Gesichter / Hände in Nahaufnahme |
| `Low` | 10 | Hauptfiguren, Waffen aus der Nähe |
| `Medium` | 20 | Standard für Welt, Gegner, Rüstungen |
| `High` | 30 | Umgebung, Pflanzen, mittlere Entfernung |
| `Highest` | 40 | Fernformen, Hintergrund, Kleinteile |
| `Default` | Projekt-`FinalRDOLambda` | Übernimmt `DefaultEngine.ini` |

---

## 2. Verlustfreie Paketkompression (Oodle Data / IoStore / ZIP)

Verifiziert in `Engine/Config/BaseGame.ini:93–106`:

- Aktuell aktiv in `DefaultGame.ini` + `BaseGame.ini`:
  - `UsePakFile=True`, `bUseIoStore=True`, `bCompressed=True`, `bShareMaterialShaderCode=True`
  - `PackageCompressionFormat=Oodle`
  - `PackageCompressionMethod=Kraken`
  - `PackageCompressionLevel_DebugDevelopment=4`, `PackageCompressionLevel_TestShipping=4`, `PackageCompressionLevel_Distribution=7`
- **Wichtige Beobachtung:** `build.ps1` übergibt derzeit kein `-distribution` an `BuildCookRun`. Shipping packt daher nur mit **Kraken Level 4** statt Level 7!
- **Verlustfreie Kandidaten zum Mitmessen (Null Qualitätsverlust):**
  1. `PackageCompressionLevel_TestShipping=7` (oder `8`) bzw. `-distribution` im Shipping-Lauf.
  2. `PackageCompressionMethod=Leviathan` (höhere Kompression als `Kraken`, etwas langsamere Dekompression — Ladezeit gegenmessen).
  3. `PackageAdditionalCompressionOptions=-compressionblocksize=256KB` (Default ist `64 KB`; größere Blöcke verbessern die Oodle-RDO-Quote spürbar, v. a. bei großen Texturen).
  4. **Wechselwirkung mit dem äußeren Deflate-ZIP:** Bereits Oodle-komprimierte `.ucas`/`.pak`-Daten lassen sich per Deflate nicht weiter verkleinern (Faktor ~1,0×), schlagen aber in der Regel ein unkomprimiertes `.ucas` + Deflate-ZIP klar. Trotzdem im Messlauf prüfen und das Jam-Limit (Kompressionsfaktor ≤ 200×) im Blick behalten.

---

## 3. Plugins, Engine-Inhalte und Staging-Kandidaten (nur Liste — noch nichts abgeschaltet)

### Bereits gut gelöst im Projekt
- `Outpost.uproject` setzt **`"DisableEnginePluginsByDefault": true`** → alle **188** standardmäßig aktiven Engine-Plugins sind bereits abgeschaltet.
- `PythonScriptPlugin` und `EditorScriptingUtilities` haben `"TargetAllowList": ["Editor"]` → werden **nicht** in Shipping/Client gepackt.
- `DefaultGame.ini` setzt `IncludePrerequisites=False` und `IncludeCrashReporter=False`; `build.ps1` nutzt `-nodebuginfo`.
- `DefaultGame.ini` deckt jetzt alle per C++/JSON geladenen Asset-Wurzelordner ab:
  - `DirectoriesToAlwaysCook`: `/Game/World`, `/Game/Characters`, `/Game/Enemies`, `/Game/Weapons`, `/Game/Drone`, **`/Game/Drones`** (ergänzt, damit die 6 Drohnen + 13 Fernformen + `M_DCH_Sky` im Paket landen).
  - `DirectoriesToNeverCook`: **`/Game/QualityTest`** (Testkarte Qualität landet niemals im Spielpaket).
  - `DirectoriesToAlwaysStageAsUFS`: `Data` (alle JSONs, `credits.txt`, UI-Bilder unter `Data/Menu`, `Data/QuestUi`, `Data/Ending`, `Data/Inventory`, `Data/Maps`, `Data/World`, `Data/Plants`), `Fonts` (`Rokkitt[wght].ttf`, `LibreFranklin[wght].ttf`) und `Sounds` (alle `.wav`-Dateien inkl. `Sounds/T1/`). Kein weiterer UFS- oder `/Game/`-Wurzelordner wird aus C++ oder JSON geladen.

### Prüfliste möglicher Einsparungen im Paket

| Nr. | Bereich / Einstellung | Ist-Stand | Geschätzter Einfluss | Risiko / Hinweis |
| ---: | --- | --- | --- | --- |
| 1 | **Vulkan Validation Layers** (`Engine/Binaries/ThirdParty/Vulkan/Win64`) | `39,28 MiB` roh im Engine-Ordner; in Development mitgestaged | Hoch (~40 MB in Dev; prüfen, ob in Shipping schon weg) | Gering — Spiel nutzt `DefaultGraphicsRHI_DX12`; falls in Shipping noch vorhanden, im Staging ausschließen |
| 2 | **Shader-Formate** (`DefaultEngine.ini`, `[WindowsTargetSettings]`) | 3 Formate aktiv: `D3D12 PCD3D_SM6`, `D3D12 PCD3D_SM5`, `D3D11 PCD3D_SM5` | Mittel–Hoch (Material- & Global-Shader mehrfach im `.ucas`) | **Bleiben vorerst unverändert** (Entscheidung Main) |
| 3 | **`bSkipEditorContent`** (`DefaultGame.ini`, `ProjectPackagingSettings`) | Nicht gesetzt (UE-5.9-Default: `false` in `BaseGame.ini:114`) | Klein–Mittel (`EditorMaterials`, `EditorMeshes`, `SlateDebug`, `Tutorial`) | Gering — `bSkipEditorContent=true` verhindert versehentliches Mitkochen von Editor-Assets; testen, ob Platzhalter-Shapes (`/Engine/BasicShapes/*`) davon unberührt bleiben |
| 4 | **Internationalization / ICU** (`DefaultGame.ini`) | `InternationalizationPreset=EFIGS` (`10,24 MiB` roh) | Klein (~2 MiB roh gegenüber `English` `8,19 MiB`) | Gering — prüfen, ob deutsche Sortierung/Umlaute mit `English` oder `EFIGS` benötigt werden |
| 5 | **Plugin `Cascade`** (`Outpost.uproject`) | Aktiv (Runtime), zieht transitiv **`Takes`** sowie `CascadeRuntime` & `CascadeVertexFactories` mit | Klein–Mittel (Code + Modul-Abhängigkeiten) | Mittel — aktuell nötig wegen zweier `fx.GPUSimulationTextureSize`-Cook-Fehler; nur abschaltbar, wenn Ursache behoben |
| 6 | **Plugin `OnlineSubsystemUtils`** (`Outpost.uproject`) | Aktiv (Runtime), zieht `OnlineSubsystem` & `OnlineServices` mit | Pflicht für Coop (`IpNetDriver`) | **Nicht abschalten** |
| 7 | **Plugin `ACLPlugin`** (`Outpost.uproject`) | Aktiv (Runtime) | Pflicht für Animationskompression (spart selbst Platz) | **Nicht abschalten** |
| 8 | **Engine-Inhalte & Platzhalter** (`DefaultGame.ini`) | Alle genutzten Ordner in `DirectoriesToAlwaysCook` (`/Game/World`, `Characters`, `Enemies`, `Weapons`, `Drone`, `Drones`); `/Game/QualityTest` in `DirectoriesToNeverCook` | Mittel–Hoch (spart veraltete Platzhalter) | Gering — veraltete Platzhalter (`beetle_runner`, `Schirmbaum_Whole`) nach Ablösung über `DirectoriesToNeverCook` / Manifest ausschließen |
| 9 | **Oodle Pak-Level & Blockgröße** (`DefaultGame.ini`) | `Kraken` Level 4, 64-KB-Blöcke | Mittel (verlustfrei) | Sehr gering — reiner Kochzeit-Mehraufwand |
| 10 | **Oodle Textur-RDO** (`DefaultEngine.ini`) | Aus (`bFinalUsesRDO=false`) | Hoch (oft 20–50 % kleinere Texturen im Paket) | Gering–Mittel — zwingend Nahbilder vergleichen (Messung 2) |

---

## 4. Einheiten-Abgleich: `build.ps1` (MiB) vs. `qualitaet-modelle.md` (MB dezimal)

Die Jam-Regeln (`docs/rules.md`) geben Binärgrößen vor (**512 MiB** ZIP = **536,87 MB** dezimal; **2 GiB** = **2.048 MiB** = **2.147,48 MB** entpackt). Die Bereichstabelle in `_bmad-output/technik/qualitaet-modelle.md` rechnet dagegen in **MB dezimal** (`1 MB = 1.000.000 Bytes`).

`game/tools/build.ps1` wurde so angepasst, dass **alle Größen in beiden Einheiten (`MB` dezimal und `MiB` binär)** ausgegeben werden, die Bereichsgrenzen exakt der Tabelle aus `qualitaet-modelle.md` entsprechen und `Get-CookedAreaKey` auch `Characters/*` (`player`) sowie `Drone/*`/`Drones/*` (`drones`) korrekt zuordnet:

| Bereich (`qualitaet-modelle.md`) | `build.ps1`-Schlüssel | Obergrenze (MB dezimal) | Entspricht (MiB binär) |
| --- | --- | ---: | ---: |
| Wald, Boden, Straßen | `plants` | 120 MB | 114,44 MiB |
| Welt mit Räumen und Nest | `world` | 90 MB | 85,83 MiB |
| Gegner und Bosse | `enemies` | 100 MB | 95,37 MiB |
| Figuren und Waffen | `player` | 80 MB | 76,29 MiB |
| Drohnen | `drones` | 10 MB | 9,54 MiB |
| Ton, Musik, Stimmen | `audio` | 40 MB | 38,15 MiB |
| Programm, Interface, Reserve | `engine` | 60 MB | 57,22 MiB |
| **Summe Bereichs-Tabelle** | | **500 MB** | **476,84 MiB** |
| **Interner Bau-Abbruch (`build.ps1`)** | `-MaxZipMiB 480` | **503,32 MB** | **480,00 MiB** |
| **Hartes Jam-Limit (`docs/rules.md`)** | fest | **536,87 MB** | **512,00 MiB** |

---

## 5. Geplante Messungen nach `"PC frei"`

Die drei Shader-Formate (`D3D12 SM6`, `D3D12 SM5`, `D3D11 SM5`) bleiben bei allen Messungen vorerst unverändert.

1. **Messung 1 (Engine + Programm leer, direkt nachdem Shipping linkt):**
   - `build.ps1 -Config Shipping -SkipCoreCheck` ohne importierte Modelle.
   - Ergebnis an Main: ZIP-Größe (MB & MiB), Anteil Engine & Programm, Top-20-Dateien im ZIP. Paket wird weder gespielt noch weitergegeben.
2. **Messung 2 (drei getrennte Läufe auf denselben importierten Inhalten):**
   - **Lauf 2a (Ist-Stand):** aktuelle Standard-Einstellungen (`Kraken` Level 4, 64-KB-Blöcke, `bFinalUsesRDO=false`).
   - **Lauf 2b (nur verlustfrei):** `PackageCompressionLevel_TestShipping=7`, `PackageAdditionalCompressionOptions=-compressionblocksize=256KB`, `bFinalUsesRDO=false` — **inklusive Ladezeit-Messung** gegen Lauf 2a.
   - **Lauf 2c (verlustfrei + Oodle-RDO):** wie Lauf 2b, zusätzlich `bFinalUsesRDO=true` (`FinalRDOLambda=20` bzw. `30`, `FinalEffortLevel=High`, `FinalUniversalTiling=Disabled`) — Größenvergleich, Ladezeit und **Nahbilder nebeneinander** gegen Lauf 2a/2b.
   - Keine Einstellung ohne Mains Freigabe ins Repo übernehmen.
