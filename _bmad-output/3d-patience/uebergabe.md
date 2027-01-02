# Patience · Übergabe Phase 1 (Vorbereitung & Blockmodell)

Stand: 2. Januar 2027 · Branch: `jam/3d-patience` · Prüfstelle: **Jam: 3D-Leitung**.  
Vorbereitungs-, Aufbau- und Materialplan: [vorbereitung.md](vorbereitung.md) · KI- und Quellenprotokoll: [ki-und-assets.md](ki-und-assets.md).

## 1. Ziel und Stand

- **Auftrag:** Phase 1 für das schwere Maschinengewehr **Patience** (Vorbereitung, Fotostudie >= 20 echte Fotos, Aufbau- und Materialplan nach Helldivers-2-Maßstab, leichtes Proportions- und Baugruppen-Blockmodell samt Prüfkonturen und Vollauflösungs-Prüfbildern). **Noch kein Hochmodell und kein 4K-Backen vor Abnahme.**
- **Gestalterische Grundlage:** `_bmad-output/concept-art-titel/relikt.webp` (breite 3-Kammer-Mündungsbremse, freiliegender Haupt- und Gaslauf, heller gefaster Laufmantel mit 3 Kühlfenstern und roter Seiteneinlage, physische Kintsugi-Goldnaht, sichtbarer Messing-Munitionsgurt, gepanzerter Munitionskasten, goldenes Reliquien-Siegel am Gehäuse).
- **Fotostudie & Tutorials:** 26 echte Wikimedia-Commons-Fotos (nur im Browser angesehen, keine Fremdbilder gespeichert, hochgeladen oder nachgezeichnet) sowie 4 YouTube-Tutorials und PBR-Referenzen mit konkreten 2-Satz-Übernahmen dokumentiert in [ki-und-assets.md](ki-und-assets.md). **Gemini Neon (High)** ist als KI-Werkzeug protokolliert.
- **Unveränderter Bestand:** Alle bestehenden Exporte unter `art-source/export/patience/` blieben unberührt.

## 2. Geprüfte Maße, Anschlüsse und Grenzen

| Prüfung | Vorgabe / Bezug | Ist im Blockmodell (`blockmodell.py`) | Status |
| --- | --- | --- | --- |
| **Knochen (8)** | `root`, `magazine`, `bolt`, `trigger`, `sight`, `jacket`, `stock`, `brake` | Alle 8 Namen, Eltern (`root`) und Ruheköpfe identisch angelegt | Eingehalten |
| **Sockets (11)** | `Grip_R`, `Foregrip_L`, `Stock`, `Muzzle` `(77,24; 0; 6,84)`, `Eject`, `Sight`, `Magazine`, `MagTarget`, `Charm`, `Seal`, `payload` `(1; 0; 14)` | Alle 11 Referenz-Sockets mit exakten Positionen/Winkeln angelegt | Eingehalten |
| **UE-Außenhülle** | `min [-22,44; -8,4637; -18,14]`, `max [77,24; 8,4637; 15,55]` cm | `min [-22,44; -8,0893; -18,14]`, `max [77,24; 7,0800; 15,42]` cm (`99,68 × 15,17 × 33,56` cm) | Eingehalten (`within_ref_bounds = true`) |
| **`Ammo_Patience`** | 4 Dreiecke, `UV0.x = Fill`, auf `root` | 4 Dreiecke (2 Quads, `UV0.x ∈ [0, 1]`) auf eigenem `root`-Träger mit Jacket-Aussparung | Eingehalten |
| **`pickup_collision` & Zeitmarken** | `Fire` 4 Bilder, `Reload` 88 Bilder (`release 0,435 s`, `insert 2,088 s`), `story_marks [7, 8]` | Alle Grenzen, Kerben (`7 + 8`) und Clip-Vorgaben im Aufbauplan festgeschrieben | Eingehalten |
| **Watchbill-Schuh (`ce823c74`)** | Platte `16 × 10 × 4,1` cm bei `(1; 0; 17,69)` cm (`Z_min = 15,64` cm) | `Patience_Sight` endet bei `Z = 15,42 cm` → **`0,22 cm` (`2,2 mm`) Luftspalt** | Eingehalten |
| **Watchbill-Bodenfreiheit** | `11,86 cm` im gelandeten Stand (`Z_Boden = -30,0 cm`) | Kasten-Kufen enden exakt bei `Z = -18,14 cm` → **`11,86 cm` Bodenfreiheit** | Eingehalten |
| **Vorderschaft bis `Foregrip_L - 10 cm`** | Ergonomie-Vorgabe `auftrag-zielhaltung.md` (Hand bis `X = 29,47 cm`) | Geripptes, abgerundetes Griffbett `X = 25,4..50,2 cm`; obere Kastenfront auf `X <= 24,35 cm` abgeschrägt; Spalt Hand-Prüfkontur zu Kasten `+0,07 cm` (unten) / `+0,92 cm` (Deckelrahmen) | Eingehalten (unten knapp, siehe Schwäche 1) |
| **Dreiecksanzahl Blockmodell** | Leichtes Phase-1-Blockmodell | **16.508 Dreiecke** (`Body 6.056`, `Magazine 5.528`, `Jacket 2.448`, `Brake 904`, `Stock 876`, `Sight 336`, `Bolt 264`, `Trigger 92`, `Ammo 4`) | Eingehalten |

## 3. Prüfbilder (1920 × 1080 WebP) & Reproduktion

| Ansicht | Bild im Repo | Prüfzweck |
| --- | --- | --- |
| **Gesamt schräg links (reines Graubild)** | [patience-block-hero.webp](bilder/patience-block-hero.webp) | Silhouette, Proportionen, Mündungsbremse, Kühlfenster, Kintsugi-Tiefe, Gurt, Kasten, Siegel ohne Normalenkarte |
| **Seitenansicht links mit Prüfkonturen** | [patience-block-seite.webp](bilder/patience-block-seite.webp) | Watchbill-Schuh (blau, `2,2 mm` Spalt), `11,86 cm` Bodenfreiheit-Säule, Spare-Hände/Schulter (orange) + `Foregrip_L - 10 cm` (grün) |
| **50-cm-Nahansicht (Schauseite)** | [patience-block-detail-50cm.webp](bilder/patience-block-detail-50cm.webp) | Kintsugi-Bruchstelle auf 45°-Fase, `Ammo_Patience`-Rahmen, Gurtbogen, Zuführschacht, Kasten-Eckschutz, Siegel |
| **Gesamt schräg rechts (reines Graubild)** | [patience-block-rechts.webp](bilder/patience-block-rechts.webp) | Auswurffenster (`Eject`), Verschluss (`Patience_Bolt`), Ladegriff, rechte Kasten- und Mantelflanke |
| **Gitternetz schräg links** | [patience-block-draht.webp](bilder/patience-block-draht.webp) | Baugruppentrennung, Kantenführung und ehrliche Sicht auf Boolean-Triangulation |

- **Skript:** [art-source/weapons/patience_v2/blockmodell.py](../../art-source/weapons/patience_v2/blockmodell.py)
- **Lokale Sicherung (nicht im Repo):** PNG-Originale, `stats.json` und `patience_blockmodell.blend` liegen lokal unter `~/.local/share/down-comes-heaven/patience-block/` (über `$HOME` aufgelöst, keine privaten Pfade im Repo).
- **Reproduktion (immer über die gemeinsame Render-Sperre):**

```sh
flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/weapons/patience_v2/blockmodell.py -- --webp-dir _bmad-output/3d-patience/bilder
```

## 4. Offene Schwächen am Blockmodell (ehrliche Selbstprüfung)

1. **Knapper unterer Hand-Kasten-Spalt bei `Foregrip_L - 10 cm` (`+0,7 mm`):** Die grüne Prüfkontur `Check_Spare_Hand_L_Back10` (`X_min = 25,27 cm`) kollidiert zwar nicht mit der vorderen Kasten-Schräge (`X = 25,20 cm`), aber `0,7 mm` Reserve reichen für gebeugte gepanzerte Finger im Spiel vermutlich nicht aus. In Phase 2 muss gegen das reale Handschuh-Mesh (`SK_Spare_A01_Gloves`) in der finalen Zielhaltung geprüft und die obere Kastenfront bei Bedarf um `1,0–1,5 cm` weiter eingezogen werden.
2. **Sichtbare kleine Ecklücke am Gurt-Zuführschacht ([patience-block-detail-50cm.webp](bilder/patience-block-detail-50cm.webp)):** Oben rechts am Rahmen des linken Gurteinlaufs (`X ≈ 7,9; Z ≈ 5,45 cm`) klafft zwischen den beiden gefasten Rahmenleisten noch eine kleine quadratische Lücke vor der Öffnung `Cut_FeedPort`. Muss vor dem Hochmodell als geschlossener Gussrahmen modelliert werden.
3. **Lange Boolean-Dreiecksfächer am Laufmantel ([patience-block-draht.webp](bilder/patience-block-draht.webp)):** Die Phase-1-Booleans für die drei Kühlfenster, die `Ammo_Patience`-Aussparung und die Kintsugi-Fuge hinterlassen lange, spitze Dreiecksfächer auf der Flanke von `Patience_Jacket`. Für das Hochmodell und das gebackene Spielmodell (Phase 2) ist eine saubere Quad-Retopologie mit Stützkanten um alle Durchbrüche Pflicht, um Schattierungsfehler beim Normalen-Backen auszuschließen.
4. **Vereinheitlichte Tonwerte innerhalb zusammengefügter Baugruppen:** In [patience-block-seite.webp](bilder/patience-block-seite.webp) und [patience-block-detail-50cm.webp](bilder/patience-block-detail-50cm.webp) teilen sich Unterteile innerhalb derselben Baugruppe denselben Grauton (z. B. rote Einlage und helle Schale innerhalb `Patience_Jacket`, Messingpatronen und Stahlkasten innerhalb `Patience_Magazine`), weil `join_objects` die `material_index`-Zuordnung vor dem Anhängen der Materialslots schrieb. Für das reine Form-Graubild unkritisch, für die Werkstofftrennung in Phase 2 werden saubere Materialplätze je Werkstoff getrennt vergeben.
5. **Grobes Blockniveau an Gurtgliedern, Kintsugi-Rändern und Goldsiegel:** Die 10 Patronen haben noch keine Auszieherrillen und keine echten zweigeteilten M9/M27-Federklammern; die Kintsugi-Naht besteht aus geraden Segmenten ohne ausgebrochene Keramiksplitter und feine Nebenrisse; das Reliquien-Siegel trägt nur ein grobes Kreuzblock-Relief statt gestufter Prägung mit Schriftring. Alle drei Punkte sind echte Phase-2-Hochmodell-Aufgaben.
6. **Statische Prüfkonturen statt Bewegungs- und Zielhaltungs-Kollisionstest:** Die `Reload`-Kurve des Gurts (`0,435–2,088 s`), ein geschwenkter Watchbill-Schuh (`swivel`/`shoe`) sowie Spares reale Hand-/Schulter-Geometrie wurden in Phase 1 nur statisch über Prüfkonturen validiert.

## 5. Nächster Schritt

Warten auf Prüfung und Freigabe durch **Jam: 3D-Leitung**. Erst nach ausdrücklichem Ja beginnt Phase 2 (Hochmodell mit sauberer Topologie und Kintsugi-/Siegel-Feingeometrie, Spielmodell im Richtwert 50.000–80.000 Dreiecke, eigene PBR-Karten im DirectX-Format, 9 getrennte Werkstoffe nach Helldivers-2-Maßstab, Rückimportprüfung sowie Bewegungs- und Passproben gegen Spare und Watchbill).
