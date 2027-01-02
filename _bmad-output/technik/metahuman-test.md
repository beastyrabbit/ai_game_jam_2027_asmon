# MetaHuman-Test (Schritt 1): Stand, Grenzen und Empfehlung

Geprüft am **2. Januar 2027** mit Unreal Engine **5.8.2** im getrennten Testprojekt unter `~/.cache/jam-metahuman` (fensterlos über `UnrealEditor-Cmd -NullRHI`, ohne Anmeldung, ohne Downloads).

## Rechte, Lizenz und Sichtprüfung (Stand 2. Januar 2027)

Geprüft auf den Live-Seiten <https://www.metahuman.com/en-US/license> und <https://www.metahuman.com/en-US/faq>:

- **Grundlizenz:** MetaHuman ab UE 5.6 gehört zur normalen Unreal-Engine-Lizenz (kostenlos bis 1 Mio. USD Umsatz). Fertige MetaHumans dürfen im Spiel genutzt und im Jam als fremdes Werkzeug von Epic angegeben werden.
- **Widerspruch bei KI auf Epics eigenen Seiten (Wortlaut vom 2. Januar 2027):**
  - Auf `faq` unter **General** (*„Can I train AI models with my MetaHuman projects?“*):
    > „Yes, you can choose to train AI models for your projects and also on Unreal Engine source code. This includes MetaHuman Creator, MetaHuman Animator and Mesh to MetaHuman.“
  - Auf `license` **und** auf `faq` unter **Pricing & licensing** (*„Are there specific restrictions around using MetaHuman characters and animation with artificial intelligence (AI)?“*):
    > „You can use MetaHuman characters and animation in workflows that incorporate artificial intelligence technology. However, you may not use MetaHuman characters or animation curves to build or enhance any database or train or test artificial intelligence, machine learning, deep learning, neural networks, or similar technologies (as further detailed in the Unreal Engine EULA). This includes the use of rendered output from MetaHuman digital characters and animation curves, if created to replicate the functionality of MetaHuman.“
- **Darf der Agent gerenderte MetaHuman-Bilder selbst ansehen?**
  - Rein nach dem Wortlaut erlaubt selbst die strengere Passage *„workflows that incorporate artificial intelligence technology“* und untersagt gerenderte Bilder nur für Datenbanken, Training/Testen von KI oder zum Nachbau der MetaHuman-Funktion.
  - **Unsere vorsichtige Regel:** Wegen des Widerspruchs auf Epics Seiten und unserer strengeren Projektregel (keine Gesichtsdateien oder Aufnahmen an KI-Modelle schicken) **schaut der Agent gerenderte MetaHuman-Bilder nicht selbst an**, bis der User das ausdrücklich anders festlegt. Bilder bleiben lokal im Cache und werden nur per Pfad zur Ansicht genannt.
- **Ablage:** Rohdaten und Exporte von MetaHumans kommen **nie** ins öffentliche Repo (privat lokal, z. B. unter `game/Content/External/MetaHumans/` in `.gitignore`). Keine echten Personen als Vorbild.

---

## 1. Was geht ohne Anmeldung und ohne Fenster, was nicht?

### Befund zu den lokalen Daten (~2 GB auf diesem Rechner)

Die vorhandenen rund 2 GB sind **nur die Basis-Plugins** (`MetaHumanAnimator` 795 MB, `MetaHumanCharacter` 761 MB, `MetaHumanCoreTechLib` 220 MB, `MetaHumanCoreML` 164 MB, `MetaHumanSDK` 22 MB, `MetaHumanLiveLink` 22 MB, `MetaHumanCrowd` 15 MB, `MetaHumanCalibrationProcessing` 11 MB).

Der optionale Inhaltsordner **`Engine/Plugins/MetaHuman/MetaHumanCharacter/Content/Optional/` („MetaHuman Creator Core Data“)** fehlt auf diesem Rechner komplett (**0 Assets gefunden**). Unreal bestätigt das beim Start im Log:

- `MetaHuman Optional Content folder not found. MetaHuman Creator plugin initialized with limited features.`
- `Texture synthesis data directory .../Optional/TextureSynthesis/TS-1.3-F_UE_res-1024_nchr-153 does not contain valid data`
- `Failed to initialize texture synthesis with default models, skin editing will be disabled`

Dadurch fehlen lokal: das Haut-Synthese-Modell, alle Körperhaut-Texturen (`Optional/BodyTextures`), alle Frisuren/Bärte/Brauen (`Optional/Grooms`), alle fertigen Gesichts-Vorlagen (`Optional/Presets`) und die festen Kompatibilitätskörper (`Optional/Body/FixedCompatibility`).

### Was im Test per Python ohne Fenster und ohne Anmeldung ging

Getestet mit `UnrealEditor-Cmd -NullRHI` über `MetaHumanCharacterEditorSubsystem` und `MetaHumanCharacterExportBlueprintLibrary`:

- `MetaHumanCharacter`-Asset anlegen und zum Bearbeiten öffnen (`create_asset`, `try_add_object_to_edit`).
- Gesicht über 79 Landmarken verformen (`get_face_landmarks`, `translate_face_landmarks`, `commit_face_state`).
- Körper über 30 Maße verformen (`get_body_constraints`, `set_body_constraints`, `commit_body_state`, u. a. Körpergröße, Schultern, Fett, Muskelanteil).
- Augen und Make-up einstellen (`commit_eyes_settings`, `commit_makeup_settings`).
- Vorschau-Pipeline auslösen (`assemble_for_preview`), graue Roh-Geometrie exportieren (`export_geometry`: Kopf, Körper, Ganzkörper) und Körper-DNA exportieren (`export_dna` für Body).

### Was NICHT ohne Core Data und/oder ohne Epic-Anmeldung geht

| Schritt | Warum blockiert | Quelle / Testbefund |
| --- | --- | --- |
| **Hautton, Alter, Hautstruktur ändern** (`commit_skin_settings`) | Fehlende lokale **Core Data** (`Optional/TextureSynthesis` & `Optional/BodyTextures`) | Stürzt im Test hart ab: `Assertion failed: BodyTexture` (`T_Chr0023_Body_N` fehlt). |
| **Vorlagen, Haare, Bart, Brauen wählen** | Fehlende lokale **Core Data** (`Optional/Presets`, `Optional/Grooms`) | 0 Assets im Asset-Registry-Scan unter `/MetaHumanCharacter/Optional`. |
| **Gesichts-Rig erzeugen** (`request_auto_rigging`) | Zwingend **Epic-Anmeldung + Cloud-Dienst** (`MetaHumanARServiceRequest` über EOS mit Bearer-Token) | Ohne diesen Schritt scheitern `can_build_meta_human`, `build_meta_human` und Kopf-DNA-Export: *„Der Charakter ist nicht geriggt.“* |
| **Haut- und Falten-Texturen erzeugen** (`request_texture_sources`) | Zwingend **Epic-Anmeldung + Cloud-Dienst** (`MetaHumanTextureSynthesisServiceRequest` über EOS) | Ohne diesen Schritt scheitern `can_build_meta_human`, `build_meta_human` und `export_materials`: *„Dem Charakter fehlen Texturen.“* |
| **Spielfertige Figur bauen** (`build_meta_human`, z. B. `UE Optimized` / `Crowd`) | `CanBuildMetaHuman` verlangt zwingend geriggtes Gesicht **und** geladene Texturquellen | Beides wurde aus Regelgründen nicht ausgelöst (keine Anmeldung, keine Launcher-Sitzung). |

---

## 2. Was müsste der User einmal selbst tun (so wenig wie möglich)?

1. **Einmalig Grunddaten nachinstallieren:** Im Epic Games Launcher bei Unreal Engine 5.8 (oder direkt in 5.9 auf dem Zielrechner) unter *Optionen* den Haken bei **MetaHuman Creator Core Data** setzen und installieren (grob ~16 GB Download / ~35 GB entpackt).
2. **Einmalig im Editor bei Epic anmelden:** Das Testprojekt im Unreal Editor öffnen, ein `MetaHumanCharacter`-Asset öffnen und oben rechts einmal mit dem eigenen Epic-Konto anmelden (damit EOS-Anmeldung für Auto-Rigging und Texturquellen aktiv ist).
3. **Ab hier zwei kurze Wege:**
   - **Automatisch per Skript:** Sobald Core Data da sind und der Login aktiv ist, kann ein Python-Skript alle Figuren im Batch erzeugen, riggen (`Joints Only`), Texturen in 1K/2K holen und als `UE Optimized` bauen.
   - **Oder manuell für Ovid in 5–10 Minuten:** Im MetaHuman-Creator-Fenster eine ältere, hagere Vorlage wählen, Hautton/Alter/kurzes graues Haar einstellen, auf **Rig erstellen (Joints Only)** → **Texturquellen herunterladen (1K/2K)** → **Zusammenbauen (`UE Optimized`, Low oder Medium)** klicken.
4. **Sichtprüfung:** Die fertigen Renderbilder (50 cm und 2 m) selbst ansehen und freigeben.

---

## 3. Erste Figur für Ovid als Bild

**In Schritt 1 noch nicht möglich.** Ohne `MetaHuman Creator Core Data` (keine Haut-Synthese, keine Körperhaut, keine Haare/Vorlagen) und ohne Epic-Anmeldung (kein Gesichts-Rig, keine Hauttexturen) liefert Unreal nur graue, ungeriggte Roh-Meshes ohne Haut und Haare. Das ergibt kein aussagekräftiges Bild für die gewünschte Qualität. Sobald der User die beiden einmaligen Schritte aus Punkt 2 erledigt hat, bauen und rendern wir Ovid sofort aus 50 cm und 2 m.

---

## 4. Größe je Kopf und je ganzem Körper, geteilte Daten und Messung

### Gemessene Rohgrößen aus dem Offline-Test (ungekochte Editor-Assets, ohne Texturen/Haare)

| Exportiertes Roh-Asset (alle LODs, grau, unoptimiert) | Roh (`.uasset`) | Deflate-9 |
| --- | ---: | ---: |
| `OvidProbe_Head.uasset` (875 Knochen, alle LODs) | 18,29 MB | 11,53 MB |
| `OvidProbe_Body.uasset` (342 Knochen, alle LODs) | 11,62 MB | 7,43 MB |
| `OvidProbe_FullBody.uasset` (342 Knochen, alle LODs) | 17,97 MB | 11,23 MB |
| `OvidProbe.uasset` (Quellasset, bleibt im Editor) | 1,53 MB | 1,53 MB |

Diese Rohwerte sind **noch keine Spiel-ZIP-Größen**: Im gekochten Windows-Bau (`UE Optimized`, `Low` oder `Medium`, `Joints Only`) entfallen Editor-Daten und höchste LODs, dafür kommen die gekochten Haut-, Augen- und Haarkarten-Texturen dazu. Epic nennt als Richtwert unter 100 MB Laufzeit-Speicher für eine optimierte Vollfigur.

### Was teilen sich mehrere Figuren?

Beim Zusammenbau über `BuildMetaHuman` mit gemeinsamem `CommonFolderPath` (z. B. `/Game/MetaHumans/Common/`) legt Unreal alle geteilten Plugin-Dateien **nur einmal** ab:

- **Geteilt (`Common`):** Haut-, Augen-, Zahn- und Haar-Mastermaterialien (`Lookdev_UHM`), Materialfunktionen, Skelette (`metahuman_base_skel`, `Face_Archetype_Skeleton`), Control Rigs, Physics Assets, Mikro-Normalen/Augen-Texturen sowie gemeinsam genutzte Frisuren (gleiche Haarkarten, andere Haarfarbe).
- **Neu je Figur:** Das eigene Kopf-Skeletal-Mesh samt Gesichts-DNA (`RigLogic`), die eigenen Kopf-Texturen (Farbe, Normalen, Cavity – bei 1K statt 4K/8K klein halten) und bei Vollkörpern zusätzlich Körper-Mesh und Körper-Texturen. Für Nebenfiguren im Hintergrund kann `MetaHumanCrowd` (noch experimentell) Instanced Skinned Meshes und gebackene Texturen teilen.

### So messen wir den echten ZIP-Anteil (Budget-Ziel: ≤ 60 MB für alle Menschen)

1. Windows-Testbau **ohne** MetaHuman kochen und als Deflate-ZIP packen → Basisgröße.
2. **1. Figur (nur Kopf)** in `UE Optimized Low` und `Medium` (`Joints Only`, 1K-Texturen, Hair Cards statt Strands) einbauen und erneut packen → Differenz = `Common` + 1. Kopf.
3. **2. Kopf** mit demselben `Common`-Ordner ergänzen und packen → Differenz = echte Kosten pro weiterem Kopf.
4. Dasselbe einmal mit **ganzem Körper** wiederholen und gegen die 60-MB-Grenze prüfen.

---

## 5. Passt es zu Unreal 5.9, unserem Skelett und unserem Gewand?

- **Unreal 5.8 → 5.9:** **Ja.** Laut Epic-Dokumentation sind `MetaHumanCharacter`-Quellassets und gebaute MetaHumans aus UE 5.8 vorwärtskompatibel zu UE 5.9. Um Neuerungen der 5.9-Pipeline zu nutzen, baut man das Quellasset in 5.9 einmal neu zusammen (`BuildMetaHuman`). In `game/Outpost.uproject` ist `DisableEnginePluginsByDefault: true` gesetzt – nötige Laufzeit-Plugins (`RigLogic`, `HairStrands`, `MetaHumanSDK`) müssen dort gezielt aktiviert werden.
- **Skelett:** Gute Ausgangslage – sowohl unsere Figuren (Spare: 70 Knochen; Ovid: 86 Knochen inkl. `neck_02`, `offer`, `censer`) als auch MetaHumans Körper (`metahuman_base_skel`, 342 Knochen) nutzen die **UE5-Standardnamen** (`root`, `pelvis`, `spine_01`–`spine_05`, `neck_01`, `neck_02`, `head`, `clavicle_l/r`, `upperarm_l/r`, `lowerarm_l/r`, `hand_l/r`, `thigh_l/r`, `calf_l/r`, `foot_l/r`).
- **Gewand und Rüstungen:** Unsere 36 Rüstungsmodule sitzen per `Leader Pose` exakt auf unserem 70-Knochen-Spare-Skelett samt Waffen-Sockets (`Weapon_R`, `Palm_L`, `Shoulder_R`). Ovids Robe und Krone sind ebenfalls eng an unseren Körper angepasst. Ein ganzer MetaHuman-Körper würde neue Gewichtung/Anpassung der Rüstungen und Retargeting unserer Clips erfordern. Ein **MetaHuman-Kopf** lässt sich dagegen direkt über die gemeinsamen Knochen (`spine_05`/`neck_01`/`neck_02`/`head`) per `Copy Pose From Mesh` auf unseren Körper setzen (Naht im Kragen verdeckt, Mimik und Lippen über `RigLogic` getrennt).

---

## 6. Empfehlung

Für Soldaten mit Rüstung (Spare, Garrity, Trupp) nur **MetaHuman-Köpfe** auf unserem eigenen Körper nutzen, weil unsere 36 Rüstungsmodule, Waffensockets und Bewegungen bereits auf unserem Skelett sitzen und wir so das 60-MB-Budget einhalten können. Bei zivilen Figuren mit sichtbaren Händen wie **Ovid** zuerst **Kopf und Hände** von MetaHuman testen und den ganzen MetaHuman-Körper nur dann übernehmen, wenn die gekochte ZIP-Größe im Test klein genug bleibt und sein Gewand sauber darüber passt.
