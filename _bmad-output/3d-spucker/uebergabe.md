# Übergabe · Spucker (Käfer A4 / Beetle Spitter) – Phase 1 (Rev 3 · Umriss-Abgleich)

Stand: 2027-01-02 · Branch: `jam/3d-spucker` · Prüfstelle: **Jam: 3D-Leitung** (für Gegenprüfung durch Main)

## Ziel und Status

- **Abgenommen durch 3D-Leitung:** Fotostudie, 51-Knochen-/8-Sollbruch-Kompatibilität, Fall-3-Budgetplan und Werkstoffplan ([vorbereitung.md](vorbereitung.md), [ki-und-assets.md](ki-und-assets.md)).
- **Blockmodell Rev 3 (Umriss-Abgleich streng nach `a4/vorlage.webp`) abgeschlossen:** Alle 4 Struktur- und Umrisspunkte von Main wurden in [blockmodell.py](../../art-source/enemies/spucker/blockmodell.py) umgesetzt, inkl. Direktvergleich neben `a4/vorlage.webp` und reinem schwarzen Silhouettenvergleich.
- **Kein Hochmodell gestartet.** Bestehende Exporte unter `art-source/export/beetle_spitter/` bleiben unverändert.

## Umsetzung der 4 Umriss-Punkte von Main (Rev 3)

| Punkt von Main (zu `4a15a06`) | Änderung in Rev 3 (`blockmodell.py`) | Verifiziert in |
| --- | --- | --- |
| **1. Rücken: große spitze, rindenartige abstehende Schuppen statt glatter Kuppel** | 5 große, scharf zugespitzte, rindenartig überlappende Schuppen-Stufen je Seite (`vane_l`/`vane_r`) mit 4 rückwärts gebogenen spitzen Rückenkamm-Zacken, tiefen V-Kerben, weit seitlich/hinten abstehenden Spitzen, organisch gewellter Mittelnaht und steil hinter den Hinterbeinen abfallendem Schwanzabschluss (sauber geerdet über `Z >= 16 cm`). | [02-seite-grau.webp](bilder/02-seite-grau.webp), [04-oben-grau.webp](bilder/04-oben-grau.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **2. Beine: gebrochene Steinplatten mit spitzen Kanten + Muskeln/Sehnen statt Roboter-Rohren** | Oberschenkel und Unterschenkel als sichtbar gedrehte, längsgerippte Muskel- und Sehnenstränge inkl. gekrümmtem Chitin-Flankenhorn zwischen Vorder- und Mittelbein; Schienbeine tragen kantige gebrochene Steinplatten mit spitz hochgezogener Kniekante, vertikaler Bruchkante und gezacktem Unterrand. | [02-seite-grau.webp](bilder/02-seite-grau.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **3. Haltung & Halsfluss: vorn höher als hinten, Horn fließt aus Hals/Rücken** | Rumpf steigt von hinten tief (`Z ≈ 44 cm`) steil nach vorn zur hohen Brust/Schulter (`Z ≈ 84–124 cm`) an; der schlankere Hornhals wächst durchgehend verbreitert direkt aus Schulter und Brustkragen empor (`lip_cm_rest` unverändert exakt bei `[114.91, 0.0, 131.54]`), gerahmt von spitzen Wangen-Blättern, offenen dunklen Augen und schlanken ovalen Blattfühlern. | [02-seite-grau.webp](bilder/02-seite-grau.webp), [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **4. Zehen: kräftiger, direkt mit Fuß verwachsen, helle Flicken weg** | Alle aufgeklebten hellen Zehenflicken komplett entfernt; massive, breit aufgefächerte, längsgerippte Klauenpfoten fließen direkt aus dem Knöchel in kräftige konische Klauen (`Z_min = 0,25 cm`). | [02-seite-grau.webp](bilder/02-seite-grau.webp), [04-oben-grau.webp](bilder/04-oben-grau.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |

## Pflicht-Prüfbilder Rev 3 (volle Auflösung, WebP im Repo)

Alle Original-PNGs, `spucker_blockmodell.blend` und `blockmodell_report.json` liegen gesichert unter `~/.local/share/down-comes-heaven/spucker-block/`.

| Ansicht | Datei | Prüfzweck |
| --- | --- | --- |
| **Direktvergleich neben `a4/vorlage.webp`** (Dreiviertel, Augenhöhe) | [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) | 1:1-Form-, Haltungs- und Detailvergleich neben der Konzeptvorlage |
| **Reiner schwarzer Silhouettenvergleich** (`a4/vorlage.webp` vs. Rev 3) | [11-vergleich-silhouette-schwarz.webp](bilder/11-vergleich-silhouette-schwarz.webp) | Ungeschönter Umriss- und Seitenverhältnis-Vergleich auf weißem Grund |
| Seite (ortho, grau, nach links) | [02-seite-grau.webp](bilder/02-seite-grau.webp) | Ansteigende Rückenlinie, spitze Rindenschuppen, Kniespitzen, Muskeln/Sehnen, Bodenhaftung |
| Oben (ortho, grau) | [04-oben-grau.webp](bilder/04-oben-grau.webp) | Weit seitlich/hinten abstehende spitze Schuppen, gewellte Mittelnaht, 6 getrennte Beine |
| Dreiviertel einzeln (persp, grau) | [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp) | Unbeschnittene Gesamtansicht in Augenhöhe |
| Nahansicht Kopf/Kehlsack/Fühler | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp) | Hals-Horn-Übergang, freie dunkle Augen, schlanke ovale Fühler, eingebetteter Kehlsack |

## Datenstand & technische Verifikation (Rev 3)

- **Skelett:** exakt **51 Knochen**, unveränderte Namen, Hierarchie, Skalierung (`1.08`) und 8 Sollbruch-Pivots aus `Beetle_Spitter.json`.
- **Umfang:** 65 Teilnetze, **48.636 Dreiecke**, reine Renderzeit 44 s über `/tmp/jam-blender-render.lock`.
- **Außenmaße Ruhepose:** `X: [-151.16, +145.99] cm` (Länge `297,2 cm`), `Y: [-143.82, +143.80] cm` (Breite `287,6 cm`), `Z: [0.25, 167.25] cm` (Höhe `167,0 cm`, alle 6 Füße sauber geerdet, kein Bodenschnitt).
- **Kollisionsfreie Abstände (cm):**
  - Ruhepose: Vorder-/Mittelbein `23,33 cm`, Mittel-/Hinterbein `22,88 cm`, Kehlsack/Vorderbein `31,58 cm`, Kehlsack Boden `49,62 cm`, Fühler/Flügel `18,02 cm`.
  - `Spit` Frame 24: Kehlsack Boden `45,32 cm`, Kehlsack/Vorderbein `21,30 cm`, Fühler/Flügel `7,74 cm` (reichlich Luft).
  - `Run`-Extrem: Vorder-/Mittelbein `11,31 cm`, Mittel-/Hinterbein `27,69 cm`.

## Offene Befunde aus dem schwarzen Silhouettenvergleich (Entscheidungspunkt für Main & 3D-Leitung)

1. **Seitenverhältnis Höhe : Breite durch festes `Beetle_Spitter.json`-Skelett begrenzt (`11-vergleich-silhouette-schwarz.webp`):**
   - `a4/vorlage.webp` hat ein nahezu quadratisches, hoch aufragendes Seitenverhältnis (`Höhe : Breite ≈ 0,96`: Beine eng unter dem Körper, Horn sehr hoch).
   - Das unveränderte `Beetle_Spitter.json`-Skelett spreizt die Beine auf `~297 × 288 cm` bei `lip_cm_rest Z = 131,54 cm` (Gesamthöhe `167 cm`), was ein flacheres Seitenverhältnis von **`Höhe : Breite ≈ 0,56`** erzwingt.
   - **Entscheidung für Main / 3D-Leitung:**
     - **Weg A (Skelett & Clips 100 % unverändert):** Rev-3-Umriss innerhalb des bestehenden `Beetle_Spitter.json`-Skeletts für Phase 2 (Hochmodell) freigeben.
     - **Weg B (Kompakteres, höheres Ruhe-Skelett näher an `0,96`):** Bein-Standbreite/-Länge ~25 % enger unter den Körper setzen und Brust/Horn ~25–30 % aufrichten (gleiche 51 Knochennamen & 11 Clips, aber neu exportierte Ruhepose + aktualisierte `lip_cm_rest`/`weak_spot_cm_rest`).
2. **Vordere Kante der ersten Rückenschuppe (`06-nah-kopf-kehlsack.webp`):** Die Vorderkante von Tier 0 wirkt nah noch etwas blockig-gerade; sie wird zu Beginn von Phase 2 geschwungen in den Schulter-/Hornkragen eingeblendet.
3. **Kleine Einkerbung an der Fühlerwurzel (`06-nah-kopf-kehlsack.webp`):** Am Übergang der Fühlerwurzel in den Hornhals zeigt sich nah ein kleiner Faltenknick, der im Hochmodell organisch verschmolzen wird.

## Nachbau (mit gemeinsamer Rechnersperre)

```sh
flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/enemies/spucker/blockmodell.py -- --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" --out-repo "_bmad-output/3d-spucker/bilder" --shots rev3
```

## Nächster Schritt

**Warten auf Rückmeldung von 3D-Leitung / Main zu Rev 3 und Entscheidung zwischen Weg A (festes Skelett beibehalten) oder Weg B (kompaktere, höhere Ruhepose).** Erst nach Bestätigung startet das Hochmodell.
