# Drohnen-Muster · Schriftliche Vorbereitung Phase 2: D01 Mote (2. Januar 2027)

**Status:** Nur schriftliche Vorbereitung (noch **keine** Modellierung, kein Backen, kein Export bis zum User-Urteil zu `D12 Watchbill`). `art-source/export/drones/` bleibt unangetastet; Gruppe 2 (inkl. `D14 Gleaner`) bleibt gesperrt.

## 1. Fester Spielvertrag & Skelett (identisch für `D01 Mote` und `D02 Telltale`)

- **Rolle:** Starter-Begleitdrohne (jeder Spieler startet mit `D01 Mote` -> hohe Nahsicht-Präsenz am Spieler).
- **Maße & Ausrichtung:** **`17,4 × 24,1 × 16,4 cm`**, Bodenursprung `(0, 0, 0)`, `+X` vorwärts, `+Z` aufwärts, Maßstab `1` (`cm`), `30 fps`.
- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **Viererrumpf mit Suchlicht**. Tauschplätze: **`F01/03/09 · A01/03/06 · B01/04`** (`R05 coil` = vier offene Schwebespulen, `K` Kapsel bleibt fest).
- **Exakte 5 Steckplätze (`attachments` aus `Mote.json`):**
  - `Frame` (`id: "button"`) -> Knochen `chassis`
  - `Face` (`id: "cyclops"`) -> Knochen `mask`
  - `Antenna` (`id: "fireflies"`) -> Knochen `receiver`
  - `Drive` (`id: "coil"`) -> Knochen `Drive`
  - `Tool` (`id: "lantern"`) -> Knochen `tool`
- **Exakte 6 Drehpunkte (`hinges_cm`, führendes Skelett & 5 Clips `AS_MT_{Hover,Bank,Brake,Takeoff,Land}` auch für `D02 Telltale`):**

| Knochen | Elternknochen | Position (X, Y, Z) in cm | Aufgabe |
|---|---|---|---|
| `root` | — | `(0.0, 0.0, 0.0)` | Bodenursprung |
| `chassis` | `root` | `(0.0, 0.0, 9.0)` | Mehrteilige Kuppelkapsel, Äquatorring, Kufen |
| `mask` | `chassis` | `(4.0, 0.0, 9.0)` | Rundes Panzervisier + AR-Optik + 2 Bernsteinlichter |
| `receiver` | `chassis` | `(-3.0, 0.0, 12.0)` | Doppel-Empfängerstäbe mit Messing-Sockeln (`Z_max = 16,4 cm`) |
| `Drive` | `chassis` | `(0.0, 0.0, 10.0)` | 4 radial gelagerte offene `R05`-Schwebespulen |
| `tool` | `chassis` | `(4.5, 0.0, 5.4)` | Kardanische Arbeitslampe mit Schutzbügelkäfig |

## 2. Konkreter Aufbauplan & Behebung aller Blockmodell-Schwächen (`mote-schraeg.webp`)

Die vier in Phase 1 festgestellten Schwächen werden im Hochmodell gezielt behoben, ohne die Silhouette oder die 6 Drehpunkte zu verändern:

1. **„Steckdosen“-Optik (`||`) & facettierter Zyklopen-Ring beheben (`Face / mask`):**
   - Der grobe 22-Segment-Tubus mit zwei aufgeklebten Rechteck-Stäben entfällt vollständig.
   - Stattdessen entsteht ein **sauber gedrehter 48-Segment-Visierkragen (High-Poly 64 Seg.)** mit markanter oberer Blendschutz-Braue, gefastem äußerem Messing-Kalibrierring, **zentraler tief versenkter konvexer AR-Optiklinse** (smaragd-türkises Multi-Coat-Glas + sichtbarer innerer Messing-/Chrom-Blendenring wie bei `D12 Watchbill`) und einer kleinen Sekundär-Sensoröffnung darunter.
   - Die **exakt zwei ruhigen Bernstein-Positionslichter** wandern als schmale, tief versenkte Seiten-Blinker in kleine geschützte Wangen-Fassungen links und rechts außen am Visierring (`Y = ±2,8 cm`) mit schmalem Schutzsteg — eindeutig militärische Sensor-Drohne, null Steckdosen-Assoziation.
2. **Klotzige Kufen durch schlanke geschmiedete Militär-Kufen ersetzen (`Frame / chassis`):**
   - Die blockigen `1,8 × 1,3 cm`-Balken werden durch **schlanke, vorn/hinten leicht hochgezogene geschmiedete Rohrkufen** mit Gabelgelenk-Anschlüssen, schräger Verstrebung in den dunklen Stahl-Äquatorring und dünner gefaster Gummisohle auf `Z = 0,00 cm` ersetzt (kompakte Verwandtschaft zu Watchbills VTOL-Kufen).
   - Die bisher glatte Kugel-Kapsel wird in **getrennte, weich gefaste CARC-Beige-Halbschalen** (`0,18–0,25 cm` Fase) über einem neutralen dunklen Stahl-Äquatorring mit echten `1,5 mm`-Schattenfugen, vertiefter oberer Wartungsluke (mit Messing-Schnellverschluss) und kleiner Heck-Abluftlamelle gegliedert.
3. **Arbeitslampe mit echter Kardangabel & Schutzbügelkäfig (`Tool / tool`):**
   - Echte 2-Achs-Kardangabel an `(4,5, 0, 5,4)` mit Messing-Drehzapfen, geripptem Lampen-Kühlkörper, vertiefter Reflektorkammer mit konvexem Schutzglas (warmes Arbeitslicht, materialseitig klar getrennt von den 2 Bernstein-Positionslichtern), **gebogenem Rundstahl-Schutzbügelkäfig** und kurzem geripptem Versorgungskabel in den Rumpfbauch.
4. **Vier offene R05-Schwebespulen (`Drive / Drive`):**
   - Vier identische Spulenmodule teilen sich **einen gemeinsamen UV-Bereich** (4× höhere Texeldichte, individuelle Verschmutzung/Abnutzung über den `Wear`-Vertex-Farbkanal!).
   - Aufbau je Spule: geschmiedeter radialer Ausleger mit Flanschschrauben am Äquatorring, gewickelter Messing-/Kupfer-Spulenkern mit leichten Hitzeanlauffarben, 3 offene Feld-Ringe in 3 verschraubten Stahl-C-Spangen mit Keramik-Isolatorbuchsen.
5. **Empfänger-Antennen (`Antenna / receiver`):**
   - Schlanke konische Stäbe mit Messing-Federsockel, Gummi-Fußmanschette und geschützten Endkappen bis exakt `Z = 16,4 cm`.
6. **Back-Disziplin aus Watchbill übernehmen:**
   - Alle T-Stöße geometrisch sauber absetzen, enger Back-Cage (`0,08–0,10 cm` passend zur `17,4 cm`-Handdrohne, `margin = 3 px`), isolierte Hoch-auf-Spiel-Paare (`chassis`, `mask`, `receiver`, `tool`, `1× coil_proto`) -> **0 Back-Schmierer aus 50 cm**.

## 3. Wiederverwendung der gemeinsamen Flottenkarten (`0 KB` Zusatzspeicher)

`D01 Mote` übernimmt beide verbindlichen Flotten-Ordner ohne eigene Zusatz-Detail- oder Decal-Karten:

- **Gemeinsamer Flotten-Decal-/Trim-Atlas (`art-source/export/drones_v2/shared_decals/T_DroneDecal_*`, `1024 px`):**
  - `red_stripe` -> scharf schablonierter karmesinroter Kennstreifen + Nadelstreifen quer über die obere CARC-Beige-Kapsel (wie bei Watchbill mit punktuellen Abplatzern an Stößen/Schrauben).
  - `seam_rivets` -> feiner Blechstoß + versenkte Schraubenreihe entlang der Kapsel-Seitenfugen.
  - `stencil_access` -> runder Dzus-Port (`PORT // 02`) auf der oberen Service-Luke.
  - `stencil_calib` -> kompaktes Kalibrierkreuz (`CALIB +X`) an der seitlichen Visierwange.
  - `hatch_vent` -> kleine Lüftungsklappe an der Kapsel-Rückseite.
  - Aufgebracht als BVH-projizierte konforme Mesh-Decals (`M_MT_Decal`, `0,09–0,12 cm` Normalen-Offset passend zum kleinen Maßstab, `CastShadow = False`, `BlendMode = Masked`, auf Fernstufe `LOD2` weggelassen).
- **Gemeinsame 512er CC0-Detailkarten (`art-source/export/drones_v2/shared_details/T_DroneDetail_*`):**
  - `T_DroneDetail_Ceramic_{N,R}` -> `M_MT_CeramicBeige`, `M_MT_Rubber`
  - `T_DroneDetail_Steel_{N,R}` -> `M_MT_DarkSteel`, `M_MT_MachinedSteel`, `M_MT_Brass`
  - `T_DroneDetail_WearRust_{N,R}` -> `M_MT_HeatMetal` (Spulenkerne / thermische Anlaufzonen)

## 4. Reale Budgetrechnung auf höchstens `1,5 MB` Eigenanteil

Durch die kompakte Größe (`17,4 × 24,1 × 16,4 cm`), 4× geteilte Spulen-UVs und den verbindlichen Flotten-Decal-Atlas genügt für `D01 Mote` **ein einziger `1024 × 1024` Textursatz (`T_MT_Main_{BaseColor,Normal,ORM}.png`, keine `CT`-Karte)** — das ergibt sogar eine höhere Texeldichte pro cm als bei `D12 Watchbill` bei halbem Texturbedarf:

| Posten (`D01 Mote` Eigenanteil) | Aufbau / Annahme | Rohdaten | Geschätzt gepackt (UE BC + Mips + Deflate) |
|---|---|---:|---:|
| **Texturen (`T_MT_Main_*`)** | `1 × 1024 × 1024`: BC1 BaseColor (`0,5 B/px`) + BC5 Normal DirectX `-Y` (`1,0 B/px`) + BC1 ORM (`0,5 B/px`), Mips `×1,333`, Deflate `×0,42` | `2,79 MB` BC+Mips | **`1,17 MB`** |
| **Netze (`LOD0–LOD2`, 5 Steckplätze)** | Ziel `LOD0 <= 14.000` Tris (inkl. `~350` Mesh-Decal-Tris), `LOD1 ~4.800`, `LOD2 ~1.500`; 15 modulare FBX ohne Bildpfade (`×0,28` Deflate) | `~0,90 MB` FBX | **`~0,25 MB`** |
| **Skelett & 5 Clips (6 Knochen)** | `AS_MT_{Hover,Bank,Brake,Takeoff,Land}.fbx` (61/61/43/61/61 Frames, 6 Knochen — von `D02 Telltale` mitgenutzt) | `~0,14 MB` FBX | **`~0,04 MB`** |
| **Gemeinsame Flottenkarten** | `shared_details` (`0,66 MB`) + `shared_decals` (`0,91 MB`) bereits im Flottensockel gezählt | — | **`0,00 MB`** *(geteilt)* |
| **Gesamter Eigenanteil `D01 Mote`** | **Zielwert `<= 1,50 MB`** | **`~3,83 MB`** | **`~1,46 MB` (`<= 1,50 MB`)** |

*Einordnung im `12 MB`-Gesamtbudget aller 6 Drohnen:*
- Gemeinsame Flottenkarten (einmalig): `1,57 MB`
- `D12 Watchbill` (abgenommen): `3,96 MB`
- `D01 Mote` (geplant): `~1,46 MB`
- **Verbleibender Spielraum für `D02 Telltale`, `D07 Sextant`, `D15 Towline`, `D10 Skim`:** **`5,01 MB`** (mit je `1× 1024` Atlas + geteilten Modul-UVs und geteiltem Mote-Skelett für Telltale sauber innerhalb von `12,0 MB` haltbar; bei Bedarf kann `T_MT_Main_*` zusätzlich auf `1024 × 512` mit `0,59 MB` halbiert werden, falls ein späteres Großmodell mehr Puffer braucht).

## 5. Nächster Schritt

Warte auf das User-Urteil zu `D12 Watchbill` (`3ffdbe21`) und die Freigabe durch **Jam: 3D-Leitung**, bevor der Bau von `D01 Mote` startet.
