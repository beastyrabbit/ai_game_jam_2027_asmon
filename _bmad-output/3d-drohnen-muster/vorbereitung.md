# Drohnen-Muster · Vorbereitung, Aufbau-, Variations- und Materialplan

**Stand:** 2. Januar 2027 (Phase 1 — Fotostudie, Aufbauplan und leichte Realismus-Blockmodelle, noch **kein** Hochmodell und **kein** 4K-Backen).
**Steuerung & Abnahme:** Jam: 3D-Leitung. Alle Verweise und Fotos stehen in [ki-und-assets.md](ki-und-assets.md).

## 1. Strikter Umfang und Sperren

Ausschließlich die **sechs vom User aus der ersten Auswahl bestätigten Drohnen (Nummern 1, 2, 4, 6, 9, 10)** mit dem bestätigten **„ja“** zur propellerlosen Antriebsrichtung:

| Tafel | Bauplan | Name | Maße L × B × H (cm) | Bewegliche Kernfunktion | Rolle in Phase 1 |
|---|---|---|---:|---|---|
| 01 | D01 | **Mote** | 17,4 × 24,1 × 16,4 | Schwenkbare Arbeitslampe, 4 offene Spulen (`R05`) | Blockmodell + Code-Anschlüsse |
| 02 | D02 | **Telltale** | 75,5 × 63,9 × 24,0 | Fühlergabel, 3 Schienenpaare (`R08`), teilt Motes Skelett/Clips | Blockmodell |
| 04 | D07 | **Sextant** | 115,5 × 128,9 × 81,8 | 6 gegenläufige Gebetstrommeln in Käfigen (`R02`) | Blockmodell |
| 06 | D12 | **Watchbill** | 151,5 × 186,0 × 113,4 | 8 Vektordüsen-Schubklappen (`R01`), 4 einziehbare Beine, trägt **Patience** | **Erstes Musterstück** (ausgearbeitetes Blockmodell) |
| 09 | D15 | **Towline** | 314,0 × 343,0 × 265,2 | 6 paarweise arbeitende Hubkolben (`R04`), abnehmbare Last & Seile | Blockmodell |
| 10 | D10 | **Skim** | 299,6 × 381,7 × 99,0 | 3 bewegliche Feldsegel-Lamellen je Flügelspitze (`R03`) | Blockmodell |

- **AUSDRÜCKLICH GESPERRT (nicht modelliert):** `D03 Lamplighter`, `D14 Gleaner`, `D09 Longhand`, `D23 Loom`, `D24 Warden`, `D30 Night Ferry`. Diese zweite Gruppe hat noch keine Bestätigung des Users; `D14 Gleaner` bleibt gesperrt.
- **Bestandsschutz:** Alle bestehenden Exporte unter `art-source/export/drones/` bleiben vollständig unverändert.

## 2. Verbindliche Urteile des Users und Designregeln

1. **Realismusmaßstab Helldivers 2:** Moderne, glaubwürdige Militärtechnik mit echter Materialdicke, mechanischen Fugen, Verschraubungen, Belastungslogik und begründeter Abnutzung. Keine Formen, Zeichen oder Rüstungen daraus kopieren.
2. **Futuristische, propellerlose Antriebe („ja“):** Keine heutigen Quadcopter-Rotoren. Stattdessen Vektordüsen (`R01`), Gebetstrommeln (`R02`), Feldsegel (`R03`), Hubkammern (`R04`), offene Schwebespulen (`R05`) und Magnetschienen (`R08`).
3. **Starke Silhouetten- und Teilevielfalt:** Gesichter, Antennen, Antriebe, Fahrwerke und Nutzlasten müssen sich je Drohne klar unterscheiden und für **8–10 Tauschvarianten je Anbauteilgruppe** über einheitliche Montageflansche vorbereitet sein.
4. **Farb- und Lichtregel:**
   - **Hauptpalette:** abgenutztes, mattes Militärbeige (CARC-Keramik/Lack) + dunkler Stahl/Graphit + gealtertes Messing + rote Lackstreifen.
   - **Weiß bleibt Tender Ovid vorbehalten.**
   - **Korrektur gegenüber Altstand:** Towline verzichtet auf grelles Sicherheitsorange und erhält ebenfalls abgenutztes Militärbeige/dunklen Stahl mit roten Warnstreifen und Messing-Beschlägen (Industrie- statt Spielzeugwirkung).
   - **Lichter:** Genau **zwei ruhige Bernsteinlichter** je freundlicher Drohne (Tag und Nacht eindeutig lesbar; keine überladenen Neon-Lichtleisten als Ersatz für echte Mechanik).

## 3. Ergebnisse aus Fotostudie (29 Fotos) und Fachanleitungen

### Was die 29 Echtfotos für unsere Konstruktion zeigen

- **Gehäuseschalen & Panzerung (Fotos 1–4, 22–25):** Militärische UAVs und Panzer bestehen nie aus einem einzelnen Klotz. Obere Wartungshauben liegen mit spürbarer Blech-/Keramikdicke (`4–12 mm`) über einem dunklen Strukturrahmen; zwischen Platten laufen echte Trennfugen (`2–5 mm`), gesichert durch versenkte Schnellverschlüsse (Dzus) oder Sechskant-Flanschschrauben. Abnutzung entsteht an Griffkanten, Lukenrändern und Staupunkten (Lack -> Grundierung -> blanker Stahl), nie gleichmäßig über die ganze Kontur. Mattes Wüstenbeige (CARC) ist kreidig-stumpf (Rauheit `0,65–0,85`), niemals glänzend.
- **Vektordüsen & Schubklappen (Fotos 5–9, 26–29):** Schubvektorklappen (F-22, F-35B, F-15, F-16) bestehen aus dicken, mehrlagigen Schaufeln mit äußerem Hitzeschild, innerer dunkler Keramik-/Titan-Auskleidung und außenliegenden Gelenkgabeln (Clevis) plus Schubstangen/Aktuatoren. Direkt an den Schublippen treten Rußabbrand, Ölspuren aus den Lagern und thermische Anlauffarben (Strohgelb -> Braun -> Violett/Blau) auf.
- **Gelenklager, Federbeine & Aktuatoren (Fotos 10–13):** Echte einziehbare Beine sind keine flachen Rechteckstäbe, sondern bestehen aus einem tragenden Außenrohr, einer blanken, verchromten Kolbenstange (Oleo), einem Knicklenker (Torque Link / Schere) gegen Verdrehen, einem schrägen Hydraulik-Einziehzylinder mit Gabelkopf und einem profilierten Fuß/Kufe mit Gummi- oder Stahl-Schleifpad.
- **Optische Sensortürme (Fotos 14–17):** FLIR-/EO-Türme (MCH-101, MH-60S) sitzen nicht plan auf der Nase, sondern in einem tiefen Blendschutz-Rahmen mit abgestufter, verschraubter Linsenfassung (Bezel), entspiegeltem tiefdunklem Glas, seitlichen Schwingungsdämpfern und gepanzerten Kabeltüllen.
- **Seilwinden, Lastgeschirr & Kufen (Fotos 18–21):** Schwere Lastaufhängungen (UH-1D, Mi-17, S-70B) zeigen eine gerillte Stahltrommel zwischen schweren Lagerwangen, Seilführungsrollen (Fairlead), geschmiedete Wirbelschäkel und Zugösen direkt an den Eckpfosten des Containers — keine in der Luft endenden Seile.

### Was wir aus den Anleitungen direkt anwenden

- **Fasen und flächengewichtete Normalen (Blender Manual Bevel & Weighted Normal, Polycount Normal Map Modeling):** Schon im Blockmodell und später im Spielnetz werden Hauptkanten mit realen Fasen (`2–5 mm`) und abgeschrägten Fugenwänden (`45°–60°`) statt senkrechter `90°`-Stufen gebaut. Dadurch bleiben Tiefe, Schattenfugen und Silhouette im reinen Graubild ohne Normalenkarte lesbar, und beim späteren Backen treten keine Projektionsfehler auf.
- **UV-Trennung & Cage-Backen (Polycount Texture Baking, 3D-Leitung `backen.md`):** Jede harte Kante bekommt beim Spielmodell einen UV-Schnitt; dicht liegende Baugruppen (Watchbills 8 Schubklappen, Beine, Sextants 6 Käfige, Towlines 6 Kolben) werden in Phase 2 getrennt oder mit explizitem Cage gebacken, damit keine Fremdkonturen übersprechen.
- **Kachelnde Detailkarten (Epic UE Detail Textures, 3D-Leitung `detailkarten.md`):** Um das 10-MB-Ziel bei 50-cm-Nahsicht zu halten, liefert ein kleiner gemeinsamer Satz kachelnder 512er Detailkarten die Werkstoff-Mikrostruktur (Keramikkorn, gebürsteter Stahl, Guss, Messing, Gummi), während die modell-eigenen Karten Formnormalen, AO, Krümmung und gezielten Verschleiß tragen.

## 4. Exakter Aufbau-, Maß-, Anschluss- und Drehpunktplan

**Gemeinsame Konventionen für alle 6 Drohnen (unverändert zum Spielvertrag):**
- Ursprung am Boden `(0, 0, 0)` in der gelandeten Ruhepose, `+X` vorwärts, `+Z` aufwärts, Maße in `cm`, Maßstab `1`.
- Führendes Skelett liegt auf `Frame` (Unreal Leader Pose), alle übrigen `attachments` nutzen dasselbe Skelett am selben Ursprung.
- 5 Animationsclips mit 30 fps: `Takeoff` (61 Frames), `Hover` (61 Frames, Loop), `Bank` (61 Frames, Loop), `Brake` (43 Frames), `Land` (61 Frames).

### 4.1 D12 Watchbill (Erstes Musterstück · 151,5 × 186,0 × 113,4 cm)

- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **acht Armen und MG**. Tauschplätze nach `baukasten.md`: **`F06/07 · A06/07 · R01/06 · W01/05`** (Antriebsreihe `R01` = neue Vektordüse `vector` aus `antriebe.md`; `K` Panzerbug/Kiel bleibt fest).
- **Steckplätze (`attachments` aus `Watchbill.json`, unverändert für den Code-Thread):**
  - `Frame` (`id: "keel"`) — Knochen: `chassis`, `strut_-1_0`, `strut_-1_1`, `strut_1_0`, `strut_1_1`
  - `Face` (`id: "visor"`) — Knochen: `brow`
  - `Antenna` (`id: "paired_fins"`) — Knochen: `antenna_-1`, `antenna_1`
  - `Drive` (`id: "vector"`) — Knochen: `Drive_-1_0..3`, `flap_-1_0..3`, `Drive_1_0..3`, `flap_1_0..3`
  - `Mount` (`id: "yoke"`) — Knochen: `swivel`, `shoe`
  - `Weapon` (`id: "patience"`) — Knochen: `payload` (im Spiel durch unveränderte Spielwaffe `Patience` ersetzt)
- **Alle 28 Drehpunkte (`hinges_cm`, gelandete Ruhepose, exakt für Code-Thread):**

| Knochen | Elternknochen | Position (X, Y, Z) in cm | Funktion / Bewegung |
|---|---|---|---|
| `root` | — | `(0.0, 0.0, 0.0)` | Bodenursprung |
| `chassis` | `root` | `(0.0, 0.0, 78.0)` | Hauptkiel, hebt im Schwebeflug um **+34 cm** an |
| `brow` | `chassis` | `(59.0, 0.0, 78.0)` | Gepanzertes Sensorvisier + zwei ruhige Bernsteinlichter |
| `antenna_-1` / `antenna_1` | `chassis` | `(-48.0, ±14.0, 90.0)` | Gepaarte Heckflossen / Richtantennen |
| `Drive_-1_0` / `Drive_1_0` | `chassis` | `(-51.0, ±62.0, 86.0)` | Äußere hintere Vektordüse |
| `flap_-1_0` / `flap_1_0` | `Drive_±1_0` | `(-58.2, ±82.0, 67.6)` | Schubklappe Düse 0 |
| `Drive_-1_1` / `Drive_1_1` | `chassis` | `(-20.0, ±53.4, 83.9)` | Hintere mittlere Vektordüse |
| `flap_-1_1` / `flap_1_1` | `Drive_±1_1` | `(-27.2, ±73.4, 65.5)` | Schubklappe Düse 1 |
| `Drive_-1_2` / `Drive_1_2` | `chassis` | `(11.0, ±44.8, 81.8)` | Vordere mittlere Vektordüse |
| `flap_-1_2` / `flap_1_2` | `Drive_±1_2` | `(3.8, ±64.8, 63.4)` | Schubklappe Düse 2 |
| `Drive_-1_3` / `Drive_1_3` | `chassis` | `(42.0, ±36.2, 79.7)` | Vordere innere Vektordüse |
| `flap_-1_3` / `flap_1_3` | `Drive_±1_3` | `(34.8, ±56.2, 61.3)` | Schubklappe Düse 3 |
| `strut_-1_0` / `strut_1_0` | `chassis` | `(-32.0, ±21.0, 58.0)` | Hintere einziehbare Oleo-Beine |
| `strut_-1_1` / `strut_1_1` | `chassis` | `(40.0, ±21.0, 58.0)` | Vordere einziehbare Oleo-Beine |
| `swivel` | `chassis` | `(0.0, 0.0, 63.0)` | Azimut-Drehkranz um Z |
| `shoe` | `swivel` | `(2.0, 0.0, 50.0)` | Elevations-Gabel um Y |
| `payload` | `shoe` | `(1.0, 0.0, 44.0)` | Waffenanschluss für unveränderte Patience (Versatz `-1, 0, -6` von `shoe`) |

- **Exakter Patience-Waffenschuh (`waffenschuh.md`):**
  - Anschlussplatte: **`16 × 10 × 4,1 cm`**, Mittelpunkt `(1.0, 0.0, 47.69)` (`X ∈ [-7, +9]`, `Y ∈ [-5, +5]`, Unterkante bei `Z ≈ 45,64 cm`, sitzt `1,94 cm` höher als in der Altstudie).
  - **Kein rückwärtiger Abschluss** hinter der Platte; Versorgungsleitungen enden oberhalb des Schafts, damit Visier und Sockel der unveränderten Spielwaffe frei bleiben.
  - Patience-Ursprung liegt auf `(0, 0, 30)` im gelandeten Modell (ihr Anschluss `(1, 0, 14)` trifft exakt `payload (1, 0, 44)`).
  - **Bodenfreiheit & Nachladen:** In Ruhe und beim Feuern **`11,86 cm`** Bodenfreiheit. Beim Magazinwechsel am Boden würde der Kasten `14,14 cm` in den Boden ragen -> **Nachladen ausschließlich im ruhigen Schwebeflug** (bei `+34 cm` Hub bleiben **`19,86 cm`** frei).
- **Realismus-Konstruktion (Blockmodell -> später Hochmodell):**
  - **Gehäuseschalen:** Getrennte obere Wartungshauben (vordere Bug-Haube, mittlere Service-Luke mit Lufteinlass-Lamellen, seitliche Schulterpanzer) mit echten `3–5 mm` Trennfugen und sichtbarem dunklem Stahl-Innenkiel darunter.
  - **8 Vektordüsen (`Drive`):** Gepfeilter Flügelkasten als tragender Holm; jede Gondel mit oberer beiger Hitzeschutzhaube, abgesetztem Stahl-Brennkammergehäuse, seitlichen Kühlkiemen, gefrästen Lageraugen an `flap_±1_j`, sichtbaren Hydraulik-Schubstangen und doppelwandiger Schubklappe mit innerer Düsenkehle.
  - **Optik (`Face / brow`):** Tief zurückgesetztes Panzervisier mit markanter Blendschutzlippe, zentraler Mehrfach-Optik (Hauptlinse + Laser-Entfernungsmesser mit gestuften Fassungsringen) und exakt **zwei ruhig sitzenden, geschützten Bernstein-Positionslichtern** an den Visierwangen.
  - **4 Einziehbeine (`strut`):** Schweres Schwenklager am Rumpf, Oleo-Außenrohr + blanke Kolbenstange, schräger Hydraulik-Aktuator, hinterer Knicklenker und breite Kufen-Aufstandsplatten auf `Z = 0`.
  - **Clips:** `AS_WB_Hover`, `AS_WB_Bank`, `AS_WB_Brake`, `AS_WB_Takeoff`, `AS_WB_Land`.

### 4.2 D01 Mote (17,4 × 24,1 × 16,4 cm)

- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **Viererrumpf mit Suchlicht**. Tauschplätze nach `baukasten.md`: **`F01/03/09 · A01/03/06 · B01/04`** (Antrieb `R05 coil` = vier offene Schwebespulen aus `antriebe.md`; `K` Kapsel bleibt fest).
- **Steckplätze (`attachments` aus `Mote.json`, unverändert für den Code-Thread):**
  - `Frame` (`id: "button"`) — Knochen: `chassis`
  - `Face` (`id: "cyclops"`) — Knochen: `mask`
  - `Antenna` (`id: "fireflies"`) — Knochen: `receiver`
  - `Drive` (`id: "coil"`) — Knochen: `Drive`
  - `Tool` (`id: "lantern"`) — Knochen: `tool`
- **Alle 6 Drehpunkte (`hinges_cm`, exakt für Code-Thread — identische Ruhepose wird von D02 Telltale geteilt):**

| Knochen | Elternknochen | Position (X, Y, Z) in cm | Funktion / Bewegung |
|---|---|---|---|
| `root` | — | `(0.0, 0.0, 0.0)` | Bodenursprung |
| `chassis` | `root` | `(0.0, 0.0, 9.0)` | Kompakter Kuppelrumpf mit 2 gespreizten Kufenfüßen |
| `mask` | `chassis` | `(4.0, 0.0, 9.0)` | Rundes Panzervisier mit 2 vertikalen Bernstein-Schlitzen |
| `receiver` | `chassis` | `(-3.0, 0.0, 12.0)` | Doppel-Empfängerstäbe mit Messing-Sockel |
| `Drive` | `chassis` | `(0.0, 0.0, 10.0)` | 4 radial montierte offene R05-Schwebespulen mit C-Haltekäfig |
| `tool` | `chassis` | `(4.5, 0.0, 5.4)` | Kardanisch schwenkbare Arbeitslampe unter der Stirn |

- **Clips (führend für Mote & Telltale):** `AS_MT_Hover`, `AS_MT_Bank`, `AS_MT_Brake`, `AS_MT_Takeoff`, `AS_MT_Land`.
- **Realismus-Konstruktion:** Mehrteilige gepresste Kuppelhaube mit versenkter Wartungsklappe und Lüftungsschlitzen, schwere Guss-Ausleger zu den vier gestapelten Kupfer-/Messingspulen in offenen Stahl-C-Ringen, echte Linsenfassung + Schutzbügel an der Hängelampe, gummierte Kufenpads auf `Z = 0`.

### 4.3 D02 Telltale (75,5 × 63,9 × 24,0 cm)

- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **drei Armen und Klopfern**. Tauschplätze: `F02/05/10 · A02/05 · R02/05` (Antrieb `R08 rails` = drei Magnetschienenpaare).
- **Steckplätze (`Telltale.json`):** `Frame` (`wishbone`, `chassis`), `Face` (`ore_reader`, `mask`), `Antenna` (`tines`, `receiver`), `Drive` (`rails`, `Drive`), `Tool` (`fork`, `tool`).
- **Skelett & Clips:** Teilt exakt dieselben 6 Drehpunkte (`root`, `chassis (0,0,9)`, `mask (4,0,9)`, `receiver (-3,0,12)`, `Drive (0,0,10)`, `tool (4.5,0,5.4)`) und die 5 Clips von **D01 Mote** (`skeleton_from: Mote`).
- **Realismus-Konstruktion:** Schlanker, gepfeilter Y-Rumpf mit geteilter Rückenabdeckung und rotem Wartungsband; drei parallele Doppel-Magnetschienen (`R08`) mit Keramik-Isolatorblöcken, Messing-Kontaktschienen und Kühlrippen; schmaler Erzleser-Bug mit zwei ruhigen Bernstein-Augen; weit vorragende, gelenkig gelagerte Doppel-Fühlergabel (`tool`) mit Messköpfen unter dem Bug.

### 4.4 D07 Sextant (115,5 × 128,9 × 81,8 cm)

- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **sechs Armen und Messring**. Tauschplätze: `F04/08 · A04/05/07 · B04/05` (Antrieb `R02 votive` = sechs gegenläufige Gebetstrommeln).
- **Steckplätze (`Sextant.json`):** `Frame` (`crown`, `chassis`), `Face` (`scanner`, `sensor`), `Antenna` (`astrolabe`, `instrument`), `Drive` (`votive`, `Drive_0..5` + `drum_0..5`).
- **Drehpunkte (`hinges_cm`):** 16 Knochen — `root (0,0,0)`, `chassis (0,0,39)` (Schwebeflug `+26 cm`), `sensor (23,0,39)`, `instrument (0,0,50)`, 6 Stationen `Drive_0..5` im Sechseck-Kranz auf Radius `54 cm` (leicht nach vorn geneigt, `Z ∈ [32.94, 45.06]`) mit koaxialen Innenwalzen `drum_0..5`. Clips: `AS_SX_*`.
- **Realismus-Konstruktion:** Gefräster sechseckiger Zentralring mit drei stabilen Landebeinen und geschmiedeten Fußtellern; zentraler halbkugeliger Sensordom mit gestuftem Fassungsring, umgeben von präzisen Messing-Astrolabium-Bögen (mit Teilungsmarken/Gelenklagern); sechs senkrechte, offene Stahl-/Messing-Schutzkäfige mit oberen/unteren Lagerglocken und innenliegenden dunklen Drehwalzen mit erhabenen Messing-Rippen/Gravurleisten; zwei ruhige Bernsteinlichter am Frontscanner.

### 4.5 D15 Towline (314,0 × 343,0 × 265,2 cm)

- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **Lastportal und Winde**. Tauschplätze: `F02/09 · A02/09 · L05/09 · R02/09` (Antrieb `R04 piston` = sechs paarweise arbeitende Hubkammern).
- **Steckplätze (`Towline.json`):** `Frame` (`portal`, `chassis`), `Face` (`grille`, `tug_head`), `Antenna` (`short_fins`, `antenna_±1`), `Drive` (`piston`, `Drive_±1_0..2` + `press_±1_0..2`), `Rigging` (`sling`, `sling`), `Cargo` (`ore_skip`, `cargo`).
- **Drehpunkte (`hinges_cm`):** 19 Knochen — `root (0,0,0)`, `chassis (0,0,191)` (Schwebeflug `+62 cm`), `tug_head (116,0,193)`, `antenna_±1 (-112, ±49, 214)`, 6 Hubkammern `Drive_±1_0..2` bei `X ∈ {-103, 0, +103}, Y = ±131, Z = 196` mit Kolben `press_±1_0..2` bei `Z = 148`, `sling (0,0,227)`, `cargo (0,0,91)`. Clips: `AS_TW_*`.
- **Realismus-Konstruktion:** Massives Industrie-Portal aus Kastenprofilen und Knotenblechen, vier lange Portalstützen bis `Z = 0` (tragen auch leer); zentrale gerillte Stahlseil-Windentrommel zwischen schweren Lagerböcken; sechs zylindrische/oktogonale Hubkammern mit Zugankern, Dampf-Auslasskrümmern und gestuften Kolbenköpfen; stumpfer Schlepperkopf mit Schutzgitter und zwei ruhigen Bernstein-Arbeitsleuchten; gespannte Stahlseile mit Schäkeln zu den 4 Eckösen des abnehmbaren Erzcontainers (`Z_min = 0,5 cm`, gerippte Seitenwände, Eckbeschläge).

### 4.6 D10 Skim (299,6 × 381,7 × 99,0 cm)

- **Baukasten-Identität (`baukasten.md`):** Bleibt erkennbar an **Flügelrumpf mit zwei Düsen / Feldsegeln**. Tauschplätze: `F03/10 · H01/02/06 · T02/10` (Antrieb `R03 sail` = zwei dreilamellige Feldsegel).
- **Steckplätze (`Skim.json`):** `Frame` (`arrow`, `chassis`), `Face` (`slit`, `snout`), `Antenna` (`rudders`, `keel_±1`), `Wing` (`delta`, `wing_±1`), `Drive` (`sail`, `Drive_±1`, `sail_±1_-1/0/1`, `jet_±1`).
- **Drehpunkte (`hinges_cm`):** 17 Knochen — `root (0,0,0)`, `chassis (0,0,46)` (Schwebeflug `+74 cm`), `snout (95,0,42)`, `wing_±1 (0, ±21, 46)`, `Drive_±1 (-58, ±147, 46)`, je drei Lamellen `sail_±1_-1/0/1` bei `(-52, ±168, 37/50/63)`, `jet_±1 (-52, ±41, 46)`, `keel_±1 (-70, ±41, 60)`. Clips: `AS_SKM_*`.
- **Realismus-Konstruktion:** Aerodynamischer Delta-Rumpf mit mehrteiliger Rumpfbeplankung, versenkter langer Dunkelglas-Sensorhaube, zwei ruhigen Bernstein-Positionslichtern an den Wangen, zwei schräg stehenden Heck-Seitenleitwerken, zwei kompakten Hilfs-Schubdüsen im Heck, zwei schlanken Landekufen auf `Z = 0` (schützen eingefaltete Segel) und zwei massiv gelagerten Flügelspitzen-Gondeln mit je drei gebogenen, über Scharniergabeln angelenkten Feldsegel-Lamellen (Halter vorn versetzt für Kurven-Freigang).

## 5. Variationsarchitektur (8–10 Varianten je Anbauteil)

- **Feste Flansch-Schnittstellen:** Jeder Steckplatz (`Face`, `Antenna`, `Drive`, `Tool`/`Mount`/`Cargo`) erhält am Rumpf eine definierte, reale Montageplatte mit Schraubenbild und freiem Hüllraum. Künftige 8–10 Varianten je Gruppe (`F01–F10`, `A01–A10`, `R01–R10`, `B01–B10`, `W01–W10` usw.) docken ohne Rumpfänderung an.
- **Keine Textur-Explosion bei Varianten:** Gemäß `qualitaet-modelle.md` teilen sich alle Drohnen und Varianten die kachelnden Mikro-Detailkarten und Material-Instanzen. Werkstätten (Cult, Bergbau, Garnison, Bodkin, Alte Technik) variieren über Tint-Parameter, Verschleiß-Schwellwerte und Lackstreifen-Masken statt eigener 4K-Kartensätze.

## 6. Materialplan und 10-MB-Speicherbudget (gepackt)

### Strikte Werkstofftrennung (kein gemeinsamer Plastik-Look)

| Werkstoff | Typ | Basis-Rauheit | Metallisch | Typischer Einsatz & Alterung |
|---|---|---:|---:|---|
| `M_Drone_CeramicBeige` | Dielektrikum (CARC/Keramik) | 0,68–0,85 | 0,0 | Hauptschalen, Hauben; matt-kreidig, Kantenabplatzer zeigen Grundierung/Stahl |
| `M_Drone_RedStripe` | Dielektrikum (Warn-/Ordenlack) | 0,55–0,72 | 0,0 | Schmale rote Kennstreifen, ausgeblichen und an Kanten abgerieben |
| `M_Drone_DarkSteel` | Metall (Struktur/Guss) | 0,42–0,62 | 1,0 | Innenkiel, Rahmen, Düsenkörper, Kufen; Schmutz in Fugen, blanke Reibstellen |
| `M_Drone_MachinedSteel` | Metall (bearbeitet/Chrom) | 0,18–0,32 | 1,0 | Oleo-Kolbenstangen, Schubstangen, Lagerbolzen, Seiltrommel; Ölfilm an Dichtungen |
| `M_Drone_HeatMetal` | Metall (Titan/Inconel) | 0,32–0,58 | 1,0 | Innere Schubklappen, Abgaslippen; Hitzeanlauffarben + matter Rußrand |
| `M_Drone_Brass` | Metall (Messing/Bronze) | 0,30–0,50 | 1,0 | Astrolabium, Spulenwicklungen, Verschraubungen, Buchsen; dunkle Patina in Rillen |
| `M_Drone_Rubber` | Dielektrikum (Gummi/Dichtung) | 0,72–0,88 | 0,0 | Kufen-Schleifpads, Kabeltüllen, Schwingungsdämpfer; staubig, völlig matt |
| `M_Drone_OpticsGlass` | Dielektrikum (Optikglas) | 0,05–0,12 | 0,0 | Versenkte Linsen hinter Blendschutz; dunkle Antireflex-Tönung |
| `M_Drone_AmberLight` | Emissiv (Bernstein) | 0,15 | 0,0 | Exakt **2 ruhige Bernsteinlichter** je freundlicher Drohne |

### Vorläufiges 10-MB-Speicherbudget (gepackt für alle 6 Drohnen + Detailkarten)

Das vorläufige Gesamtziel für Drohnen im gepackten Spiel-ZIP liegt bei **10 MB** (`qualitaet-modelle.md`). Um trotz Helldivers-2-Realismus innerhalb dieser Grenze zu bleiben, kombinieren wir **Modul-UV-Wiederverwendung** (identische Einzelmodule teilen sich denselben UV-Raum, individuelle Alterung über Vertex-/Masken-Offset) mit **gemeinsamen 512er Detailkarten**:

| Posten | Aufbau / Auflösung | Geschätzt gepackt (MB) |
|---|---|---:|
| Gemeinsame Detailkarten (5 Werkstoffe) | 5 × 512 px kachelnde Normal + Roughness-Detail (BC5/BC4) | ~1,0 MB |
| **D12 Watchbill** (Musterstück) | 2048 px Rumpf/Visier + geteilte Düsen-UV (1× für 8 Düsen) + ORM/Normal/Maske | ~2,0 MB |
| **D15 Towline** | 1024–2048 px Portal/Container + geteilte Hubkammer-UV (1× für 6 Kolben) | ~1,5 MB |
| **D10 Skim** | 1024–2048 px Delta-Rumpf + gespiegelte Flügel-/Segel-UV | ~1,3 MB |
| **D07 Sextant** | 1024 px Krone/Astrolabium + geteilte Walzen-UV (1× für 6 Trommeln) | ~1,0 MB |
| **D01 Mote + D02 Telltale** | 512–1024 px (kleine Begleiter, Spulen-/Schienen-UVs geteilt) | ~0,9 MB |
| Netze (LOD0–LOD2), 5 Skelette, 25 Clips & 6 Sky-Fernformen | Kompakte FBX/Unreal-Assets (Mote & Telltale teilen Skelett + Clips) | ~2,1 MB |
| **Gesamtschätzung Phase 2** | **Alle 6 bestätigten Drohnen + gemeinsame Detailkarten** | **~9,8 MB (≤ 10 MB)** |

*Hinweis:* Die tatsächliche gepackte Größe entsteht erst durch den Unreal-Paketbau (`platz-sparen.md`). Sollte ein Paket über 10 MB laufen, werden zuerst die Fernstufen und die Grundkarten der weit entfernten Verkehrs-Drohnen (Towline/Skim) auf 1024 px reduziert — nie das Nahmuster Watchbill oder die gemeinsamen 512er Detailkarten.

## 7. Vorgemerkte Auflagen der 3D-Leitung für spätere Phasen der übrigen 5 Drohnen (noch gesperrt)

Gemäß Sichtprüfung Phase 1 (`df57b073`, 2. Januar 2027) werden folgende Punkte für die späteren Muster/Serien nach User-Freigabe von `D12 Watchbill` verbindlich vorgemerkt (in Phase 2 **nicht** modelliert):
- **D01 Mote:** Zyklopen-Ring sauber fasen/glätten, weniger „Steckdosen-Look“ (`||`) am Visier, feiner ausgearbeitete Kufen und echter Schutzbügel-Käfig an der Arbeitslampe.
- **D15 Towline:** Strukturell gegliederte Portalbeine, detaillierter Container mit Eckbeschlägen, geschmiedete Schäkel/Seilführungen und echte Kühlrippen/Dampfkrümmer statt glatter Kisten und Balken.
- **D10 Skim:** Sauber verlaufender aerodynamischer Rumpf-Flügel-Übergang, feiner profilierte Feldsegel-Lamellen und gefederte Kufen.
