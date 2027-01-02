# Läufer 06f · Kopf-Spielfassung (LOD0–LOD2 · 2K DirectX `-Y`)

[Vergleich 50 cm Seitenlicht](laeufer-06f-vergleich-50-seitenlicht.webp) · [Vergleich 50 cm Grau](laeufer-06f-vergleich-50-grau.webp) · [Vergleich 2 m Seitenlicht](laeufer-06f-vergleich-200-seitenlicht.webp) · [Vergleich 2 m Grau](laeufer-06f-vergleich-200-grau.webp)

[Vergleich 52 cm Stirn & Schnabel](laeufer-06f-vergleich-stirn-52.webp) · [Vergleich 90 cm schräg vorn](laeufer-06f-vergleich-90-seitenlicht.webp) · [Spielfassung 2 m](laeufer-06f-game-kopf-200.webp) · [Spielfassung 50 cm Auge](laeufer-06f-game-auge-50.webp) · [Spielfassung 52 cm Stirn](laeufer-06f-game-stirn-52.webp) · [Spielfassung 60 cm Maul](laeufer-06f-game-maul-60.webp) · [Gitternetz](laeufer-06f-game-netz-200.webp)

Links steht das Hochmodell (`11.434.248` Dreiecke), rechts die zurückgelesene Spielfassung (`79.916` Dreiecke, 2K-Karten in DirectX `-Y`, identische Kamera, Beleuchtung und gemeinsame 512er-Detailkarten). Jede Einzelansicht hat `1.296 × 864` Pixel.

## Exportpaket (`RunnerHead06f`)

Importordner: [RunnerHead06f](../../art-source/export/enemies/RunnerHead06f/) · [Materialzuordnung](../../art-source/export/enemies/RunnerHead06f/materials.json) · [Prüfprotokoll](../../art-source/export/enemies/RunnerHead06f/check.json)

| Datei | Größe (Byte) | Inhalt / Prüfung |
| --- | ---: | --- |
| `SM_RunnerHead06f.fbx` | 2.344.924 | LOD0 · 79.916 Dreiecke, 40.082 Punkte, 9 Slots, 0 Kontakte, 0 offene/umgedrehte/nicht-mannigfaltige Kanten, Rückimport-Positions- und UV-Fehler `0,0`, Basis-Fehler max. `1,82e-5` |
| `SM_RunnerHead06f_LOD1.fbx` | 1.119.292 | LOD1 · 31.966 Dreiecke, 16.032 Punkte, alle 9 Slots, 0 flache UVs, 0 unerwartet offene/umgedrehte/nicht-mannigfaltige Kanten |
| `SM_RunnerHead06f_LOD2.fbx` | 465.164 | LOD2 · 12.785 Dreiecke, 6.421 Punkte, alle 9 Slots, 0 flache UVs, 0 unerwartet offene/umgedrehte/nicht-mannigfaltige Kanten |
| `Head06f_Color.png` | 4.037.453 | 2048 × 2048 RGB sRGB Grundfarbe (6 px Randdilatation, kein eingebackener Schatten) |
| `Head06f_Normal.png` | 5.948.403 | 2048 × 2048 RGB linear, **DirectX `-Y` (Unreal-nativ, Grün beim Import NICHT umkehren)** |
| `Head06f_ARCT.png` | 7.818.392 | 2048 × 2048 RGBA linear: R Umgebungsabschattung (`0,754` Schnitt), G Rauheit, B Krümmung, A Dicke (`0,729` Schnitt, 16 cm) |
| `Head06f_Mineral.png` | 210.425 | 512 × 512 L linear · gemeinsame kachelnde Detailhöhe für Chitin, Panzer, Hauer, Zähne, Fühler |
| `Head06f_Hide.png` | 242.269 | 512 × 512 L linear · gemeinsame kachelnde Detailhöhe für Haut, Zahnfleisch, Zunge, Gaumen |
| **Gesamt (ohne JSON)** | **22.186.322** | **21,16 MiB roh vor Unreal-Kompression** (LOD0 + Karten allein: 20,60 MB) |

- **Ausdehnung (LOD0 nach Rückimport):** `76,950 × 126,623 × 86,838 cm`, Halsöffnung bei `X = 42 cm` (`246` Randkanten).
- **UV-Atlas (SLIM / `MINIMUM_STRETCH`):** `2.677.298` belegte Pixelmitten (`63,83 %` Belegung), **0 Überlappungen**, **0 flache oder umgedrehte UVs**, kleinstes UV-Dreieck `0,0161 px²`, Flächen-Stretch `p50 = 1,057`, `p95 = 1,357`, `p99 = 1,763`.
- **Kontakte & Schließweg (`S = 12`):** `0` Kontakte im Hochmodell (`11.434.248` Tris) und `0` im Spielnetz (`79.916` Tris). Schließweg bei 6,5° (`bite06f.py`): mindestens `2,70 mm` im Spielnetz und `5,16 mm` im Hochmodell (`ambiguous_cells = 0`).
- **Normalen-Verifikation:** Die Cycles-Vergleichsbilder lesen `Head06f_Normal.png` über einen einmaligen Grün-Flip (`1 - G`) zurück nach OpenGL `+Y`; Licht- und Schattenrichtung an allen Poren, Stufen, Fühlerrippen und Hauer-Rillen decken sich 1:1 mit dem Hochmodell.

## Formverlust-Messung (Hochmodell zu LOD0-Spielnetz)

Obere Schranke des Abstands jedes geprüften Hochmodell-Punktes zum Spielnetz-Dreieck (ohne Texturen, in Millimetern):

| Bereich | Median (`p50`) | 95 % innerhalb von (`p95`) | Größter Messwert (`max`) |
| --- | ---: | ---: | ---: |
| **Braue (`Brow`)** | 0,303 mm | 1,829 mm | 8,865 mm |
| **Stirn (`Crown`)** | 0,433 mm | 2,083 mm | 7,752 mm |
| **Schnabelspitze (`Beak`)** | 0,109 mm | 0,551 mm | 1,214 mm |
| **Schläfe & Augen (`Temple`)** | 0,292 mm | 1,493 mm | 6,490 mm |
| **Hauer gesamt (`Tusk`)** | 0,187 mm | 0,916 mm | 4,157 mm |
| **Hauer-Scheide (`TuskSheath`)** | 0,256 mm | 1,301 mm | 4,157 mm |
| **Fühler-Fächer (`Fan`)** | 0,262 mm | 2,427 mm | 4,768 mm |
| **Wange (`Cheek`)** | 0,266 mm | 1,491 mm | 5,081 mm |
| **Kinn (`Chin`) / Kinnspitze (`ChinTip`)** | 0,335 / 0,148 mm | 1,763 / 0,841 mm | 5,648 / 2,144 mm |
| **Unterkiefer (`Mandible`)** | 0,396 mm | 2,114 mm | 7,068 mm |
| **Zahnfleisch oben / unten** | 0,283 / 0,260 mm | 1,418 / 1,363 mm | 3,650 / 2,570 mm |
| **Zunge (`Tongue`)** | 0,288 mm | 1,432 mm | 3,087 mm |
| **Zähne oben / unten** | 0,071 / 0,065 mm | 0,302 / 0,259 mm | 1,086 / 0,878 mm |

## Bildvergleich Hochmodell vs. Spielfassung

- **Aus 2 m (Seitenlicht):** Hochmodell und Spielfassung sind praktisch nicht unterscheidbar. Silhouette, Brauenbruch, Kalkkruste, Rippenfächer-Fühler, faltige Hauer-Scheide, scharfe Hauer-Rillen und feuchter Augenglanz sitzen deckungsgleich.
- **Aus 50 cm (Auge, Braue, Hauer-Scheide) & 52 cm (Stirn & Schnabel):** Die 2K-DirectX-Normalenkarte bewahrt die gestanzten Chitin-Poren, die abgeplatzten Kalkkrusten-Ränder, die neuen feinen Poren und schrägen Kratzer auf der Schnabelspitze sowie die schärferen Hauer-Rillen sehr klar.
- **Offene / sichtbare Grenzen (ehrlich aus dem Graubild):** Im reinen Graubild ohne Normalenkarte verliert der Fühler-Fächer seine 9 feinen Zwischenfurchen (sie kommen in der Spielfassung aus der 2K-Normale, der Umriss bleibt voll erhalten), die steilste Brauenkerbe wird minimal weicher (`8,87 mm` statt `13,80 mm` in 06) und die Nebenaugen-Lider sind leicht gröber facettiert. Alle Materialien sind bisher in Cycles geprüft; der Test im dunklen Sumpfwald-Licht der Engine steht noch aus.
