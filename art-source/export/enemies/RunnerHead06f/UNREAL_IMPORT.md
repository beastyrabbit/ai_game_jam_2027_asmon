# Unreal Engine 5.9 · Import- und Material-Testpaket `RunnerHead06f`

Dieses Paket enthält die abgenommene Spielfassung des Läuferkopfs `06f` (`SM_RunnerHead06f.fbx` + `LOD1`/`LOD2`), 2K-Karten im Unreal-Format (**DirectX `-Y`**) sowie die beiden gemeinsamen 512px-Detail-Höhenkarten. Es ist direkt für den ersten Sicht- und Lichttest in Unreal Engine 5.9 (Auge, Nässe, Detailkarten, Sumpflicht) gedacht.

## 1. Dateien im Paket (`22,19 MB` roh vor UE-Kompression)

| Datei | Inhalt | Maße / Budget |
| --- | --- | --- |
| `SM_RunnerHead06f.fbx` | Kopf `LOD0` (statisches Testnetz mit Halsansatz) | `79.916` Tris · `40.082` Verts · `77 × 127 × 87 cm` |
| `SM_RunnerHead06f_LOD1.fbx` | Entfernungsstufe `LOD1` | `31.966` Tris · `16.032` Verts |
| `SM_RunnerHead06f_LOD2.fbx` | Entfernungsstufe `LOD2` | `12.785` Tris · `6.421` Verts |
| `Head06f_Color.png` | Grundfarbe (`Base Color`) | `2048 × 2048` · **sRGB AN** |
| `Head06f_Normal.png` | Gebackene Normalenkarte | `2048 × 2048` · **Linear · DirectX `-Y`** |
| `Head06f_ARCT.png` | Kanalgepackt (`R`=AO, `G`=Roughness, `B`=Curvature, `A`=Thickness) | `2048 × 2048` · **sRGB AUS · Alpha behalten** |
| `Head06f_Mineral.png` | Gemeinsame kachelnde Höhenkarte für Panzer, Hauer, Zähne, Fühler | `512 × 512` · **Linear · Graustufe** |
| `Head06f_Hide.png` | Gemeinsame kachelnde Höhenkarte für Haut, Zahnfleisch, Gaumen, Zunge | `512 × 512` · **Linear · Graustufe** |
| `materials.json` | Maschinenlesbare Slot-Werte (IOR, Detail-cm, Stärke, Coat, SSS) | JSON |
| `check.json` | Rückimport-, UV-, Kontakt- und Formverlust-Prüfbericht | JSON |

## 2. Import-Einstellungen in Unreal Engine 5.9

### Static Mesh (`SM_RunnerHead06f.fbx`)
- **Import Scale:** `1.0` (Einheit ist bereits Zentimeter).
- **Normal Import Method:** `Import Normals` (oder `Import Normals and Tangents`).
- **Normal Generation Method:** `MikkTSpace` (Tangentenfehler gegen Blender-Bake liegt bei max. `1,82e-5`).
- **Generate Lightmap UVs:** **AUS** (dynamisches Lumen-Licht).
- **LODs:** Im Static Mesh Editor unter `LOD Settings` `SM_RunnerHead06f_LOD1.fbx` als `LOD1` (Screen Size ~`0.35`) und `SM_RunnerHead06f_LOD2.fbx` als `LOD2` (Screen Size ~`0.12`) zuweisen.

### Texturen
- `Head06f_Color.png`: Compression `Default (DXT1/5, BC1/BC3)`, **`sRGB = true`**.
- `Head06f_Normal.png`: Compression `Normalmap (BC5)`, **`sRGB = false`**, **`Flip Green Channel = false`** (Grünkanal ist bereits DirectX `-Y`; doppeltes Umkehren würde Poren und Risse invertieren).
- `Head06f_ARCT.png`: Compression `Default` (BC3 mit Alpha) oder `UserInterface2D` nur zum Vergleich, **`sRGB = false`**, **`Compress Without Alpha = false`** (wichtig, damit `A = Thickness` erhalten bleibt).
- `Head06f_Mineral.png` & `Head06f_Hide.png`: Compression `Grayscale (G8)` oder `Alpha (BC4)`, **`sRGB = false`**, Address X/Y = `Wrap`.

## 3. Materialaufbau (`M_RunnerHead_Master` + 9 Instanzen aus `materials.json`)

Alle 9 Material-Slots teilen sich dieselben drei 2K-Karten (`Color`, `Normal`, `ARCT`). Die Unterschiede je Werkstoff kommen aus den Parametern in `materials.json`:

1. **Basis-PBR:**
   - `Head06f_Color` → `Base Color`
   - `Head06f_ARCT.R` → `Ambient Occlusion`
   - `Head06f_ARCT.G` → `Roughness`
   - `Head06f_ARCT.B` → Curvature (optional für leichte Kantenaufhellung / Instanz-Abnutzung)
   - `Head06f_ARCT.A` → Subsurface-Dicke (Mittelwert über 5 Innenstrahlen, auf `16 cm` normiert; heller = dicker).
2. **Gemeinsame Triplanar-Detailkarten (ohne Basis-Normale zu überschreiben):**
   - `Head06f_Mineral` (`16,9 cm` Kachelgröße, Blend `0,4`) oder `Head06f_Hide` (`13,7 cm`, Blend `0,4`) über `LocalPosition` (Rest-Space Triplanar) samplen.
   - Aus der linearen Höhe per `PerturbNormalLQ` / `NormalFromHeightmap` (Höhenskala `distance_cm` und `strength` getrennt halten) eine Detail-Normale ableiten und per **`BlendAngleCorrectedNormals`** mit `Head06f_Normal` mischen.
   - **Sonderregel `Head06f_Temple`:** Detail-Stärke mit `saturate(2.8 * ARCT.G - 1.0)` maskieren. So bleibt der glatte, feuchte Lidrand spiegelglatt, während die matte Schläfenhaut feine Poren zeigt.
3. **Auge (`Head06f_Lens`) – Nässe & Glanzpunkt:**
   - Shading Model: **`Clear Coat`** (oder Substrate Clear-Coat-Slab).
   - `Detail = None` (Hornhaut glatt und artefaktfrei lassen).
   - `Specular = 0.68`, `Clear Coat = 1.0`, `Clear Coat Roughness = 0.022`, `IOR = 1.43` (über Specular/Substrate).
   - Wichtig für den Test: Der scharfe Lichtpunkt entsteht auf der konvexen Hornhaut über der goldenen Iris – nicht künstlich in die Farbe malen.
4. **Feuchtes Maul (`Head06f_Gum`, `Head06f_Palate`, `Head06f_Tongue`):**
   - `Clear Coat = 0.44`, `Clear Coat Roughness = 0.115`, `Subsurface Weight = 0.085` (über `ARCT.A`), warm-organischer Streuton (**kein Rot**).
   - Detail-Höhenkarte `Head06f_Hide` mit sehr geringer Tiefe (`0,007`–`0,008 cm`).
5. **Trockene Hartteile (`Head06f_Carapace`, `Head06f_Tusk`, `Head06f_Tooth`, `Head06f_Fan`):**
   - `Clear Coat = 0.0`, `Metallic = 0.0`, `Specular = 0.50`, Detail-Höhenkarte `Head06f_Mineral` (`distance_cm`: Panzer `0,072`, Hauer/Fühler `0,020`, Zähne `0,018`).
   - `Head06f_Fan` zusätzlich leichtes `Subsurface Weight = 0.085` für dünnes Chitin im Gegenlicht.

## 4. Kurze Prüfcheckliste in Unreal 5.9

- **50 cm Auge & Lid:** Scharfer, klarer Glanzpunkt auf der Linse; feuchter Übergang am unteren Lidrand; matte, porige Schläfenhaut.
- **50 cm Stirn & Schnabel:** 3D-Poren vertieft (nicht nach außen gestülpt – prüft DirectX `-Y`), feine Kratzer auf der vorderen Schnabelfläche lesbar, Panzer überwiegend trocken und matt.
- **2 m Sumpflicht (dunkler Wald + Streiflicht):** Form der Brauenstufen, Fühler-Rippen und Hauer klar vom Hintergrund getrennt; Übergang `LOD0 → LOD1 → LOD2` ohne sichtbares Springen.
