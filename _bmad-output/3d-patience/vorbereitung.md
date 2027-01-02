# Patience · Vorbereitung, Maße, Aufbau- und Materialplan (Phase 1)

Stand: 2. Januar 2027 · Branch: `jam/3d-patience` · Prüfstelle: **Jam: 3D-Leitung**.  
Quellen- und KI-Protokoll: [ki-und-assets.md](ki-und-assets.md).

## 1. Ziel und gestalterische Einordnung

**Patience** ist das schwere Maschinengewehr der Heavy-Assault-Rolle (`item_id: patience`, 75 Schuss im Kasten, 520 Schuss/min nach ca. 0,5 s Anlaufzeit mit `spinup_interval_multipliers = [1.55, 1.30, 1.12]`, 600 Schuss Reserve).

Die gestalterische Grundlage ist die Waffe im vorläufig bestätigten Titelbild `_bmad-output/concept-art-titel/relikt.webp` (siehe `_bmad-output/concept-art-figuren/entscheidungen.md`, Abschnitt „Patience und Titelbild“):
- **Breite, gefaste Mündungsbremse** mit drei tiefen vertikalen Gasauslässen je Flanke.
- **Sichtbarer Doppel-/Stufenlauf** mit schwerem Hauptlauf und unterem Gas-/Rücklaufzylinder zwischen Mantel und Mündungsbremse.
- **Heller, gepanzerter Laufmantel** aus gefasten Verbund-/Keramikplatten mit drei schrägen Kühlfenstern oben und einer zurückgesetzten **tiefroten Seitenplatte**.
- **Mit Gold reparierte Bruchstelle (Kintsugi)**, die als echter physischer Riss mit unregelmäßiger Gold-Lötnaht schräg durch die rote Seitenplatte und in den hellen Laufmantel zieht.
- **Sichtbarer gegurteter Messing-Munitionsgurt**, der eng gebogen aus dem gepanzerten Kasten in das dunkle Stahlgehäuse einläuft.
- **Gepanzerter Munitionskasten** unter dem Gehäuse mit hellen Schutzblechen, rotem Frontstreifen, dunklen Stahlecken, Verriegelungskragen und Bodenkufen.
- **Goldenes Reliquien-Siegel** in dunkler Metallfassung an der linken Gehäuseflanke oberhalb des Griffs (zusätzlich bleibt der bestehende Wechsel-Slot `Seal` am vorderen Laufmantel bündig bedienbar).
- **Realismus-Maßstab:** Helldivers 2 (glaubwürdige Mechanik, echte Materialdicke, getrennte Werkstoffe, begründete Abnutzung; keine Formen, Zeichen oder Rüstungen daraus kopieren).

Bestehende Exporte unter `art-source/export/patience/` bleiben in Phase 1 vollständig unverändert.

## 2. Unveränderliche technische Grenzen

Alle technischen Schnittstellen aus `origin/jam/modelle:art-source/export/patience/Patience.json` und `_bmad-output/modelle/stand.md` („Patience · H7“) werden exakt beibehalten.

### Koordinatensystem und Außenhülle

- **Blender-Arbeitsraum:** 1 Einheit = 1 cm, `+X` nach vorn (Mündung), `+Y` nach links (Schauseite in `relikt.webp`), `+Z` nach oben.
- **Unreal-Export (`ue_reference_sockets`, `ue_bounds_cm`):** Y gespiegelt (`Y_UE = -Y_Blender`, also `+X` vorn, `+Y` rechts, `+Z` oben).
- **Referenz-Außenmaße (UE):** `min = [-22,44; -8,46366; -18,14]` cm, `max = [77,24; +8,46366; +15,55]` cm, Gesamtgröße `99,68 × 16,93 × 33,69` cm.

### Skelett (8 Knochen, unveränderte Namen, Hierarchie und Ruheköpfe)

| Knochen | Elternknochen | Ruheposition Blender (cm) | Zugeordnetes Mesh | Abnehmbar (`removable_bones`) | Animiert (`moving_bones`) |
| --- | --- | --- | --- | --- | --- |
| `root` | — | `(0,00; 0,00; 0,00)` | `Patience_Body` + `Ammo_Patience` | Nein | Nein |
| `magazine` | `root` | `(19,40; 0,00; -3,30)` | `Patience_Magazine` | Ja | Ja (`Reload`) |
| `bolt` | `root` | `(9,00; 0,00; 7,60)` | `Patience_Bolt` | Nein | Ja (`Fire`, `Reload`) |
| `trigger` | `root` | `(3,10; 0,00; 0,80)` | `Patience_Trigger` | Nein | Ja (`Fire`) |
| `sight` | `root` | `(0,50; 0,00; 13,89)` | `Patience_Sight` | Ja | Nein |
| `jacket` | `root` | `(31,00; 0,00; 11,80)` | `Patience_Jacket` | Ja | Nein |
| `stock` | `root` | `(-17,00; 0,00; 6,00)` | `Patience_Stock` | Ja | Nein |
| `brake` | `root` | `(65,48; 0,00; 6,84)` | `Patience_Brake` | Ja | Nein |

### Referenz-Sockets (11 Anschlüsse, unverändert)

| Socket | Knochen | Position UE (cm) | Position Blender (cm) | Rotation / Hinweis |
| --- | --- | --- | --- | --- |
| `Grip_R` | `root` | `(0,00; 0,00; 0,00)` | `(0,00; 0,00; 0,00)` | Identität; an Spare `Weapon_R` |
| `Foregrip_L` | `root` | `(39,47; -1,30; -2,276)` | `(39,47; +1,30; -2,276)` | UE Quat `[-0.27563733, 0, 0, 0.96126175]` (Blender `+32°` um X); an Spare `Palm_L` |
| `Stock` | `root` | `(-22,44; -3,38; 3,50)` | `(-22,44; +3,38; 3,50)` | UE Quat `[0, 0, 0.05233602, 0.99862957]` (Blender `-6°` um Z); an Spare `Shoulder_R` |
| `Muzzle` | `brake` | `(77,24; 0,00; 6,84)` | `(77,24; 0,00; 6,84)` | Identität; Mündungskrone |
| `Eject` | `root` | `(8,00; +7,16; 8,05)` | `(8,00; -7,16; 8,05)` | Identität; Hülsenauswurf rechts |
| `Sight` | `root` | `(0,50; 0,00; 13,89)` | `(0,50; 0,00; 13,89)` | Slot `visier` |
| `Magazine` | `magazine` | `(19,42; 0,00; -3,22)` | `(19,42; 0,00; -3,22)` | Slot `magazin` (mitbewegt beim Nachladen) |
| `MagTarget` | `root` | `(19,42; 0,00; -18,14)` | `(19,42; 0,00; -18,14)` | Unterkante Kasten / Zielpunkt Greifen |
| `Charm` | `stock` | `(-18,78; -4,87; 3,80)` | `(-18,78; +4,87; 3,80)` | Slot `haken` (links am Schaft) |
| `Seal` | `jacket` | `(45,32; -5,89; 5,13)` | `(45,32; +5,89; 5,13)` | Slot `siegel` (flacher Montagesitz links vorn am Mantel) |
| `payload` | `root` | `(1,00; 0,00; 14,00)` | `(1,00; 0,00; 14,00)` | Anschluss an Watchbill-Waffenschuh |

### Munitionsanzeige, Aufhebebox, Zeitmarken und Story-Kerben

- **`Ammo_Patience`:** 4 Dreiecke (2 Quads, links und rechts auf `root`), Material `M_Ammo_Patience`, Parameter `Fill = saturate(rounds / 75)`, Emission bei `UV0.x < Fill`. Lage beidseitig in einem eigenen, direkt an `root` befestigten Rahmen (`X = 17,79..30,23`, `Z = 6,13..7,09`, `|Y| ≈ 6,35` cm) mit passender Aussparung in `Patience_Jacket`, sodass das Display auch bei ausgeblendetem `jacket` nicht schwebt.
- **`pickup_collision`:** Box auf `root`, `QueryOnly`, `overlap = Pawn`, `center_cm = [27,4; 0,0; -1,295]`, `half_extents_cm = [50,84; 9,46366; 17,845]` (Hülle `X ∈ [-23,44; +78,24]`, `Y ∈ [-9,46; +9,46]`, `Z ∈ [-19,14; +16,55]` cm). Die neue Geometrie bleibt vollständig innerhalb der Ruhehülle `[-22,44..77,24] × [-8,46..+8,46] × [-18,14..+15,55]` cm.
- **Animationen (30 fps):**
  - `Fire`: 4 Bilder (`0,000–0,100 s`), `shot = 0,000 s`, `eject = 0,03333 s`, `reset = 0,100 s`; `bolt` fährt `-3,05 cm` in X zurück, `trigger` kippt um `0,23 rad` um Y.
  - `Reload`: 88 Bilder (`0,000–2,900 s`), `release = 0,435 s`, `clear = 0,900 s`, `exchange = 1,270 s`, `insert = 2,088 s` (`insert_fraction = 0,72`), `latch = 2,460 s`, `ready = 2,900 s`; `magazine` fährt max. `-26 cm` in Z und `+5 cm` in Blender-Y (`-5 cm` UE-Y) aus und kehrt bei `2,088 s` exakt in den Sitz zurück.
- **Story-Markierungen (`story_marks = [7, 8]`):** Auf der linken Wange von `Patience_Stock` bleibt die eingesetzte Erinnerungsplatte mit 7 oberen Messing-Kerben und 8 unteren hellen Stahl-Kerben erhalten.

### Vorderschaft-Ergonomie (`Foregrip_L` bis `-8 cm` / `-8,4 cm`, Zielhaltung `(12 / 6 / 162)` cm)

- Gemäß Ergänzungen der 3D-Leitung und von Main (`auftrag-zielhaltung.md`) benötigt die linke Hand vor dem Munitionskasten eine echte, griffige Auflagefläche mit **mindestens `8 cm` Rückzugsweg** hinter dem unveränderten Socket `Foregrip_L (39,47; +1,30; -2,276)`.
- **Umsetzung und Live-Prüfung gegen `SK_Spare_A01_Gloves.fbx` (Phase 2 Rev 2):**
  - Das weich auslaufende, gerippte Gummi-Vorderschaftbett (`Patience_Body`) reicht durchgehend von **`X = 22,6 cm` bis `50,0 cm`** (Cosinus-Rippen ohne harte Absätze, vorn sauber mit gefastem Handstopp + Riemenöse abgeschlossen).
  - Der **wirklich flache, breite gepanzerte Munitionskasten** nach `relikt.webp` sitzt bündig direkt unter Gehäuse und Zuführschacht (`X = 8,85..23,60 cm` → `14,75 cm` lang; `Y = -7,65..+7,65 cm` → `15,30 cm` breit; `Z = -8,85..-0,25 cm` → `8,60 cm` hoch, Seitenverhältnis `1,72 : 1` / Frontverhältnis `1,78 : 1`).
  - **Live-BVH-Messung gegen Spares gepostes Handschuh-Mesh (`SK_Spare_A01_Gloves.fbx`):**
    - `Foregrip_L` nominal: **`0` Überschneidungen**.
    - **`Foregrip_L - 8 cm` (`X = 31,47 cm`, Handschuhkante `X_min = 24,055 cm`):** **`0` Überschneidungen**, **`+0,53 cm` (`5,3 mm`) realer Luftspalt** vor dem Kasten (kollisionsfreier Maximal-Rückzug **`8,4 cm`**!).
    - Rechte Hand (`Grip_R`): **`0` Überschneidungen** mit dem Kasten (`4,49 cm` Luft), Abzugsfinger frei im kräftigen abgerundeten Abzugsbügel.
  - **Watchbill-Bodenfreiheit:** Durch den flachen, breiten Kasten steigt die Bodenfreiheit im gelandeten Stand von `11,86 cm` auf **`21,15 cm`** (`30,00 - 8,85 cm`, sicher `>= 11,86 cm`). Hinweis: Der unveränderte Socket `MagTarget (19,42; 0; -18,14)` liegt dadurch `9,29 cm` unter der neuen Kastenunterkante.

## 3. Watchbill-Anschluss und Bodenfreiheit (Prüfung & Absicherung)

Auswertung gegen `jam/drohnen:_bmad-output/drohnen/waffenschuh.md` und `PatienceFit.json` (Stand `ce823c74`):

1. **Einbaulage:** Watchbill-`payload` liegt bei `(1, 0, 44)` cm im gelandeten Drohnenmodell; Patience-`payload` bei `(1, 0, 14)` cm. Dadurch liegt der Waffenursprung `Grip_R (0, 0, 0)` bei `(0, 0, 30,0)` cm über dem Boden (`Z = -30,0 cm` im Waffenraum).
2. **Anschlussplatte (alt vs. aktuell):**
   - Im alten Studienstand (`Patience.json`: `drone_plate_center_cm = [1, 0, 15,75]`, Maße `16 × 10 × 4,1 cm`) reichte die Plattenunterseite bis `Z = 13,70 cm` und schnitt `Patience_Sight` um `1,85 cm` sowie das Gehäuse um `0,19 cm`.
   - Im aktuellen Drohnenstand `ce823c74` (`waffenschuh.md`) wurde die Anschlussplatte um `1,94 cm` auf `(1, 0, 47,69)` cm angehoben — im Waffenraum also **`center = (1,0; 0,0; 17,69)` cm**, `X ∈ [-7,0; +9,0]`, `Y ∈ [-5,0; +5,0]`, **`Z ∈ [15,64; 19,74]` cm**. Der rückwärtige Abschluss entfällt; die Leitungen enden über dem Schaft.
3. **Konstruktive Absicherung in Patience v2:**
   - **Visierhöhe begrenzen:** `Patience_Sight` bleibt im gesamten Bereich `X ∈ [-7,0; +9,0]` strikt auf **`Z_max <= 15,45 cm`** (mindestens `1,9 mm` echte Luft unter der aktuellen Watchbill-Platte bei `Z = 15,64 cm`, innerhalb der bisherigen Hülle `15,55 cm`).
   - **Abnehmbarer Visier- und Sockelbereich:** Die obere Gehäuseschiene (`Patience_Body`) bleibt unter der Watchbill-Platte bei `Z <= 13,89 cm` (mit vertieften Quernuten bei `Z = 13,72 cm`), sodass selbst bei abgenommenem Visier (`sight` ausgeblendet) eine flache, verriegelbare Andockfläche genau am `payload`-Punkt `(1, 0, 14)` liegt.
   - **Bodenfreiheit exakt sichern:** Die Unterkante der Bodenkufen von `Patience_Magazine` endet exakt bei **`Z = -18,14 cm`** (`MagTarget`). Damit bleiben im gelandeten Stand exakt **`30,00 - 18,14 = 11,86 cm` Bodenfreiheit**. Beim Nachladen sinkt der Kasten weiterhin auf `-14,14 cm` unter Bodenniveau (`hover_only`, im Schwebeflug bei `34 cm` Hub bleiben `19,86 cm` frei).
   - **Kollisionsfreiheit am Schaft und Auswurf:** Über dem Schaft (`X < -7 cm`) steigt die obere Kontur nicht über `Z = 12,4 cm`, sodass die Watchbill-Leitungen oberhalb des Schafts frei bleiben.

## 4. Baugruppen-Aufbauplan

| Baugruppe (Knochen) | Mechanische Funktion & Form nach `relikt.webp` + Fotostudie | Anschlüsse / Besonderheiten | Ziel-Dreiecke LOD0 (Phase 2) |
| --- | --- | --- | ---: |
| `Patience_Body` (`root`) | Massives gefrästes und genietetes Stahlgehäuse, Zuführdeckel mit Scharnier und Riegel, Zuführschacht links für den Gurt, Hülsenauswurffenster rechts (`Eject`), tiefer Pistolengriff mit starkem Abzugsbügel (`Grip_R`), langes geripptes Vorderschaft-Griffbett (`X = 25,4..50,2 cm` für `Foregrip_L` bis `-10 cm` nach hinten ohne scharfe Kanten), tragender Innenlauf + unteres Gas-/Rücklaufrohr, rundes goldenes Reliquien-Siegel in dunkler Metallfassung links am hinteren Gehäuse (`X ≈ -2,2`, `Z ≈ 6,25`), geschützter Trägerrahmen für `Ammo_Patience` | Hält `Grip_R`, `Foregrip_L`, `Stock`, `Eject`, `Sight`, `MagTarget`, `payload`; Innenlauf reicht bis in `brake` | ~22.000 |
| `Patience_Jacket` (`jacket`) | Heller gepanzerter Laufmantel (`X = 13..54,5 cm`) aus gefasten oberen Verbundplatten mit **3 tief eingeschnittenen schrägen Kühlfenstern** je Seite (Blick auf dunklen Innenlauf!), zurückgesetzter **tiefroter Seitenpanzerung** mit Verschraubungen, und **physischer Kintsugi-Bruchstelle** (schräg gezackter Plattenbruch durch rotes Inlay und helle Oberschale mit erhabener/bündiger Gold-Lötnaht) | Aussparung für `Ammo_Patience`; bündige ebene Aufnahme am Socket `Seal (45,32; +5,89; 5,13)` | ~13.000 |
| `Patience_Brake` (`brake`) | Breite, wuchtige 8-fach gefaste Block-Mündungsbremse (`X = 65,4..77,24 cm`), deutlich breiter als der Lauf (`±4,6 cm`), mit **3 tiefen durchbrochenen vertikalen Prallkammern** je Seite, dicker Mündungskrone und massivem Gewindekragen am Laufübergang | Mündungspunkt exakt `Muzzle (77,24; 0,0; 6,84)` | ~4.500 |
| `Patience_Magazine` (`magazine`) | Kompakter gepanzerter Munitionskasten (`X = 8,4..25,6`, obere Frontkante auf `X <= 24,5 cm` abgeschrägt für freie linke Hand bei `Foregrip_L - 10 cm`, `Z = -18,14..-3,2 cm`) mit hellen gefasten Seitenwangen, rotem Front- und Seitenstreifen, dunklen Stahl-Eckwinkeln, Verriegelungskragen oben (`Magazine`), Deckelverschlüssen, Bodenkufen (`Z = -18,14`) und **sichtbarem gegurtetem Messing-Munitionsgurt** (10 starre Flaschenhals-Patronen mit dunklen Stahl-Zerfallgliedern im engen Bogen links aus dem Kasten in den Gehäuse-Zuführschacht) | Bewegt sich komplett mit `magazine`; linke Gurtführung deckt sich mit `relikt.webp`, rechte Seite bleibt sauber geschlossen/Auswurf frei | ~17.000 |
| `Patience_Stock` (`stock`) | Schwerer gefaster Schulterkolben (`X = -22,44..-10,5 cm`) mit abgesetzter oberer Wangenauflage, rutschfester gerippter Gummi-Schaftkappe, Riemen-/Hakenöse am `Charm`-Socket und eingelassener linker Erinnerungsplatte (`story_marks = [7, 8]`) | Kontaktpunkt exakt `Stock (-22,44; +3,38; 3,50)` | ~5.500 |
| `Patience_Sight` (`sight`) | Kompaktes, flach bauendes Militär-Reflex-/Prismenvisier (`X = -3,6..+4,8`, `Z = 13,89..15,45 cm`) mit geklemmtem Schienenfuß, seitlichen Klemmschrauben, abgeschrägter gepanzerter Sonnenblende und tief sitzender dunkler Optiklinse | Strikte Maximalhöhe `Z <= 15,45 cm` für Watchbill-Luftspalt | ~3.000 |
| `Patience_Bolt` (`bolt`) | Schwerer Verschlussträger im Auswurffenster rechts mit geriffeltem Ladegriff und Abziehnut (`X = 4,8..13,4`, `Z = 5,8..9,5`) | Fährt im `Fire`- und `Reload`-Clip `-3,05 cm` in X ohne Gehäusedurchdringung | ~2.000 |
| `Patience_Trigger` (`trigger`) | Gebogener schwerer Abzug mit geriffelter Fingerfläche im Abzugsbügel (`Pivot = 3,1; 0; 0,8`) | Kippt im `Fire`-Clip `0,23 rad` um Y | ~500 |
| `Ammo_Patience` (`root`) | 2 flache Quads (4 Dreiecke) links und rechts bündig im `root`-Anzeigerahmen | `M_Ammo_Patience`, `UV0.x ∈ [0, 1]` | 4 |
| **Gesamt (Ziel Phase 2)** | **Richtwert `qualitaet-modelle.md`: 50.000–80.000 Dreiecke (LOD0)** | LOD1 ~25.000 (Watchbill-Nahstufe), LOD2 ~9.000 | **~67.500** |

## 5. Werkstoffplan nach Helldivers-2-Maßstab

Kein Einheitslook, kein falscher Plastikglanz. Jede Oberfläche hat getrennte Werte für Albedo, Metall, Rauheit und geplante Detailkarte (Phase 2). Normalenkarten werden für Unreal im **DirectX-Format (`-Y`)** gebacken; Datenkarten (`ORM` + `CT`) linear ohne sRGB, Grundfarbe in sRGB.

| Werkstoff | Einsatzorte | Albedo (sRGB-Richtwert) | Metallic | Roughness | Alterung, Schmutz & Detailkarte (Phase 2) |
| --- | --- | --- | ---: | ---: | --- |
| **1. Dunkler Waffenstahl (phosphatiert)** | Gehäuse, Zuführdeckel, Lauf, Gasrohr, Stahlecken, Gurtglieder | `#24272B` (nie rein schwarz) | `0,85` (Kanten `1,0`) | `0,45–0,60` (Kanten `0,24`) | Abrieb an scharfen Fasen und Ladegriff, dunkles Waffenöl am Verschluss (`R 0,26`), heller Staub in Schraubenköpfen/Fugen (`M 0,0`, `R 0,82`); feine Walz-/Guss-Detailkarte |
| **2. Helle Schutzbleche (Keramik-Verbund)** | Laufmantel-Oberschale, Munitionskasten-Wangen | `#C8BFA9` (warmes Knochenweiß/Sand) | **`0,00`** (nur in tiefen Abplatzungen `1,0`) | **`0,58–0,74`** (matt!) | Kein Plastikglanz; abgeschlagene Kanten legen dunkle Grundierung und blanken Stahl frei; Rauchspuren nahe vorderer Kühlfenster; matte Lack-/Keramik-Detailkarte |
| **3. Rote Panzer-Einlage** | Flankenplatte im Mantel, Front-/Seitenstreifen am Kasten | `#6E1E1A` (entsättigtes Feldrot) | **`0,00`** | `0,54–0,68` | Abplatzungen direkt entlang der Kintsugi-Bruchkante und um Schraubenköpfe; dunkler Fugenschmutz in der Rahmensicke |
| **4. Bremsen- & Laufstahl (hitzebeansprucht)** | Breite Mündungsbremse, Laufkronen, Verschlussführung | `#36393E` bis bronze/bläulich angelassen | `0,96–1,00` | `0,30–0,46` (Ruß `0,88`) | Tiefschwarzer matter Pulverruß (`M 0,0`, `R 0,88`) in den 3 seitlichen Gasauslässen; blanke Frontkanten; feine Dreh-/Bürstspuren |
| **5. Patronenmessing & Kupfer** | Sichtbarer Munitionsgurt, obere 7 Story-Kerben | Messing `#C79B46`, Kupfer `#B86B43` | `1,00` | `0,22–0,34` | Hülsenhals durch Glühen leicht matter/dunkler (`R 0,38`); deutlicher Kontrast zu den matten dunklen Stahlgurtgliedern (`R 0,60`) |
| **6. Kintsugi-Goldnaht** | Physische Reparaturnaht durch rotes Inlay und helle Mantelplatte | `#D6A83A` (warmes Reparaturlot-Gold) | `0,98` | `0,26–0,38` | Unregelmäßige Breite und leicht gewölbtes Profil; dunkler Oxid-/Fugenschatten unmittelbar an den gebrochenen Keramikrändern |
| **7. Goldenes Reliquien-Siegel** | Rundes Prägesiegel links am hinteren Gehäuse | `#B88A30` (gealtertes Gussgold) | `0,92` | `0,34–0,50` (Fugen `0,68`) | Erhabene Prägekanten abgegriffen/heller (`R 0,28`), vertiefte Ringe dunkel patiniert; sitzt tief in dunkler Stahl-/Messingfassung |
| **8. Gummi & Griffschalen** | Pistolengriff, gerippter Vordergriff, Schaftkappe | `#1E1F22` | **`0,00`** | `0,72–0,88` | Handkontaktstellen leicht abgegriffen (`R 0,58`), Staub in der Riffelung (`R 0,90`); feine Gummi-Körnung |
| **9. Optikglas & Visier-Eloxal** | Linse und Gehäuse von `Patience_Sight` | Glas `#0B1418`, Gehäuse `#292C30` | Glas `0,00`, Alu `0,75` | Glas `0,06`, Alu `0,48` | Linse tief in Sonnenblende, dunkler bernstein/smaragdgrüner Entspiegelungsreflex statt hellem Spiegel |

### Geplantes Textur- und Speicherbudget (Phase 2)

- **Kartenauflösung:** Hauptwaffe als Nahansichts-Waffe mit 1× 4096er Satz (oder 2048er Grundkarten + geteilte 512er Detailkarten je Werkstoff gemäß Packmessung in `qualitaet-modelle.md`, damit das Gesamtbudget Figuren + Waffen von 80 MB gepackt nicht gesprengt wird).
- **Kartenbelegung (wie `backen.md`):** `T_Patience_C` (sRGB), `T_Patience_N` (linear, DirectX `-Y`), `T_Patience_ORM` (linear: R = AO, G = Roughness, B = Metallic) + optional `T_Patience_CT` (Curvature/Thickness für Abnutzung).

## 6. Vergleichstabelle · Vorlagen vs. Phase-1-Blockmodell vs. offen für Phase 2

| Bauteil / Werkstoff | Was Vorlagen (`relikt.webp` + 26 Fotos) zeigen | Was unser Phase-1-Blockmodell zeigt | Was noch fehlt (Phase 2 / offen) |
| --- | --- | --- | --- |
| **Mündungsbremse & Läufe** | Massive 8-fach gefaste Blockbremse mit 3 tiefen seitlichen Prallkammern, starker Mündungswand und sichtbarem Hauptlauf + Gasrohr | Korrekte Breite/Länge bis `X = 77,24 cm`, 3 echte durchbrochene Seitenkammern, Hauptlauf + unteres Gasrohr + Laufkragen | Gewindekragen-Feingeometrie, innere Prallflächen, Hitzeverfärbung und Rußtextur |
| **Laufmantel & Kintsugi-Bruch** | Helle gefaste Keramikplatten mit 3 schrägen Kühlfenstern, rote Seiteneinlage und verzweigter goldener Kintsugi-Bruch | Gestufter Mantel mit 3 echten Kühlöffnungen, abgesetztem rotem Inlay und eingeschnittener physischer Bruchfuge mit Goldnaht-Volumen | Feine Nebenrisse, abgeschlagene Keramiksplitter an der Bruchkante, versenkte Inbusschrauben, Hochmodell-Bake |
| **Munitionskasten & Gurt** | Gepanzerter Kasten mit Verriegelungskragen, Eckwinkeln, Bodenkufen und eng geführtem Messing-Zerfallgurt | Kasten exakt bis `Z = -18,14 cm`, Verriegelungskragen, Eckschutz, Frontstreifen und 10 starre Patronen mit Gurtgliedern im Bogen ins Gehäuse | Detaillierte M9/M27-Federklammern, Auszieherrille der Hülsen, genietete Deckelverschlüsse, Kantenabrieb an den Rippen |
| **Gehäuse & Goldenes Siegel** | Schweres genietetes Stahlgehäuse, Zuführdeckel, Hülsenauswurf rechts, rundes geprägtes Goldsiegel in dunkler Fassung über dem Griff | Gestuftes Gehäuse, Auswurföffnung rechts, beweglicher Verschluss, gefasstes rundes Siegel-Volumen + bündige `Seal`-Fläche vorn + `Ammo_Patience` | Gestuftes Präge-Relief im Siegel, Scharnierbolzen, Zuführklinken, echte Kantenfasen und Schweißnähte |
| **Griffe, Schaft & Visier** | Rutschfester Pistolengriff, gerippter Vordergriff, schwerer Kolben mit 7+8 Story-Kerben, kompaktes Visier unter Watchbill-Schuh | Exakte Ausrichtung an `Grip_R`, `Foregrip_L`, `Stock`, `Charm`, Story-Kerben-Platte, flaches Visier `<= 15,45 cm` mit Watchbill- und Hand-Prüfkonturen | Ergonomische Griff-Riffelung, feine Klemmschrauben, Optikglas-Material und Live-Passprobe mit Spares finalem Handschuh-Mesh |
