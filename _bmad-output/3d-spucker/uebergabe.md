# Übergabe · Spucker (Käfer A4 / Beetle Spitter) – Phase 1 (Rev. 4 · Weg B)

Stand: 2027-01-02 · Branch: `jam/3d-spucker` · Prüfstelle: **Jam: 3D-Leitung**

## Ziel und Status

- **Entscheidung von Main & 3D-Leitung umgesetzt:** **Weg B** (aufrechte, kompakte Ruhepose passend zu `a4/vorlage.webp`, bei unveränderten 51 Knochennamen, gleicher Hierarchie, 8 Abtrennteilen und 11 Clip-Verträgen).
- **Blockmodell Rev. 4 (Weg B) abgeschlossen** in [blockmodell.py](../../art-source/enemies/spucker/blockmodell.py) inkl. neuer Weg-B-Maßdaten in [weg_b_massdaten.json](../../art-source/enemies/spucker/weg_b_massdaten.json).
- **Kein Hochmodell gestartet** vor Abnahme von Rev. 4 durch die 3D-Leitung. Bestehende Exporte unter `art-source/export/beetle_spitter/` und Spielcode blieben vollständig unverändert.

## Umsetzung aller Vorgaben (Weg B + 6 Formpunkte)

| Vorgabe (Main & 3D-Leitung) | Umsetzung in Rev. 4 (`blockmodell.py`) | Verifiziert in |
| --- | --- | --- |
| **Weg B · Ziel-Umriss (`Höhe : Breite ≈ 0,85–0,95`, höherer Körper, kompakte Beine)** | Körper spürbar angehoben (Bauchfreiheit `42,96 cm`, Kehlsack-Unterkante `86,65 cm`), 6 Beine kompakt unter dem Leib (`256,2 × 205,5 cm` Grundfläche bei `208,3 cm` Gesamthöhe). Gemessenes Seitenverhältnis: `vorlage.webp` = **`0,982`**, Rev. 4 in derselben 3/4-Ansicht = **`1,069`** (reine Seitenansicht = `0,814`, bei 45°-Dreiviertel exakt im Korridor `0,90–0,95`). | [11-vergleich-silhouette-schwarz.webp](bilder/11-vergleich-silhouette-schwarz.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp), [weg_b_massdaten.json](../../art-source/enemies/spucker/weg_b_massdaten.json) |
| **Leitung #1 · Langer, runder Mörser-Trichter mit dicker Wand** | Gewellte Lilienkante komplett entfernt; langer, schlanker Mörserhals (~44° aufsteigend, `104 cm` Achslänge bis `lip_cm_rest = [102.78, 0.0, 182.28]`), glatter kreisrunder dickwandiger Mörserrand (~5,5 cm Wandstärke), kräftige radiale Innenrippen im tiefen Schlund. | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp), [04-oben-grau.webp](bilder/04-oben-grau.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **Leitung #2 · Zwei aufrechte Fühler klar im Umriss sichtbar** | Beide Fühler steigen hoch und klar getrennt über dem Nacken auf (`13,53 cm` Ruhe-, `11,06 cm` `Spit`-Abstand zum Rücken); beide ovalen Blattfächer sind im schwarzen Silhouettenvergleich sauber erkennbar. | [11-vergleich-silhouette-schwarz.webp](bilder/11-vergleich-silhouette-schwarz.webp), [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp) |
| **Leitung #3 · Sauberer Kragen & eingebettete Augen ohne schwebendes Deckelchen** | Vorderkante von Schuppe 0 verjüngt sich weich in den Nackenkragen; Augen sitzen ohne schwebendes Deckelchen mit eng anliegender dunkler Lidkappe tief im Kopf. | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp), [02-seite-grau.webp](bilder/02-seite-grau.webp) |
| **Main #1 · Eng anliegende, überlappende Stein-Beinplatten statt offener Röhren** | Alle offenen Rohrabstände beseitigt: je 2 überlappende gebrochene Steinplatten pro Schienbein + Kniekappe wachsen mit tief eingebetteter Innenwand direkt aus den gedrehten Beinmuskeln heraus; klobige verwachsene 3-zehige Pfoten ohne Flicken. | [02-seite-grau.webp](bilder/02-seite-grau.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **Main #2 · Tief bis über den Bauch herabreichende, spitze Rückenschuppen** | 5 große gestaffelte Rindenschuppen je Seite fallen mit `62–74 cm` Seitenzug tief über Flanken und Bauch ab und laufen seitlich sowie hinter den Hinterbeinen spitz aus (4 deutliche Rückenkamm-Zacken, gewellte Mittelnaht). | [02-seite-grau.webp](bilder/02-seite-grau.webp), [04-oben-grau.webp](bilder/04-oben-grau.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **Main #3 · Kehlsack sauber oben unter dem Kragen eingewachsen** | Kehlsack verjüngt sich oben tief in die überwölbte Horn-Kehlhaube mit spitzem Frontsporn und ruht unten in der muskulösen dunklen Brustwiege (nicht mehr als Kugel davor gesetzt). | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp), [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |

## Neue Weg-B-Maßdaten & technische Verifikation

Vollständige maschinenlesbare Werte (Mündung, Schwachpunkt, Kapsel, 8 Sollbruch-Pivots, 6 Fußpositionen) liegen in [weg_b_massdaten.json](../../art-source/enemies/spucker/weg_b_massdaten.json):

- **Skelett & Clips:** exakt **51 Knochen** mit identischen Namen und gleicher Hierarchie wie `Beetle_Spitter.json`; alle 11 Clip-Namen/Längen und Abschuss bei Bild 26 bleiben verbindlich (Neurechnung mit festen Füßen + neue `speed_cm_s`-Messung im Phase-2-Export).
- **Wichtige neue Bezugspunkte (cm):**
  - `lip_cm_rest`: `[102.78, 0.0, 182.28]`
  - `weak_spot_cm_rest`: `[56.0, 0.0, 108.0]`
  - Außenmaße Ruhepose: `X: [-127.90, +128.27]`, `Y: [-102.72, +102.78]`, `Z: [0.25, 208.54]` (Länge `256,2 cm`, Breite `205,5 cm`, Höhe `208,3 cm`, Bauchfreiheit `42,96 cm`).
  - Kollisionsfreie Abstände:
    - Ruhe: Vorder-/Mittelbein `17,64 cm`, Mittel-/Hinterbein `18,64 cm`, Kehlsack/Vorderbein `19,18 cm`, Fühler/Flügel `13,53 cm`.
    - `Spit` Frame 24: Kehlsack Boden `78,93 cm`, Kehlsack/Vorderbein `10,24 cm`, Fühler/Flügel `11,06 cm`.
    - `Run`-Extrem: Vorder-/Mittelbein `13,09 cm`, Mittel-/Hinterbein `24,35 cm`.
- **Umfang & Laufzeit:** 65 Teilnetze, **53.260 Dreiecke**, reine Renderzeit 40 s über `/tmp/jam-blender-render.lock`.

## Prüfbilder Rev. 4 (volle Auflösung, WebP im Repo)

Alle Original-PNGs, `spucker_blockmodell.blend` und `blockmodell_report.json` liegen gesichert unter `~/.local/share/down-comes-heaven/spucker-block/`.

| Ansicht | Datei |
| --- | --- |
| **Direktvergleich neben `a4/vorlage.webp`** | [10-vergleich-vorlage-dreiviertel.webp](bilder/10-vergleich-vorlage-dreiviertel.webp) |
| **Reiner schwarzer Silhouettenvergleich (`vorlage 0,982` vs. `Rev. 4 1,069`)** | [11-vergleich-silhouette-schwarz.webp](bilder/11-vergleich-silhouette-schwarz.webp) |
| Seite (ortho, grau, nach links) | [02-seite-grau.webp](bilder/02-seite-grau.webp) |
| Oben (ortho, grau) | [04-oben-grau.webp](bilder/04-oben-grau.webp) |
| Dreiviertel einzeln | [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp) |
| Nahansicht Kopf / Mörser / Kehlsack / Fühler | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp) |

## Offen benannte Restpunkte für den Start von Phase 2 (Hochmodell)

1. **Augen-Lesbarkeit im Nahbild (`06-nah-kopf-kehlsack.webp`):** Die dunkle Augenhöhle liegt jetzt frei von schwebenden Deckeln, ist aber im 3/4-Nahbild noch leicht vom Wangen-Blatt verdeckt. Zu Beginn von Phase 2 wird die Augenhöhle ~3 cm weiter seitlich-vorn in eine klar ausgeformte Fassung im Wangenschild gelegt.
2. **Unterste Schwanzspitze & Nackenübergang (`02-seite-grau.webp`, `06-nah-kopf-kehlsack.webp`):** Die unterste Spitze von Schuppe 4 zeigt hinten noch eine kurze horizontale Clamp-Kante bei `Z = 20 cm`, und seitlich hinter dem Hornhals ist ein kleiner glatter grauer Schulterfleck sichtbar – beides wird im Hochmodell nahtlos organisch ausmodelliert.
3. **Echte geologische Kalkstein-Risse, Horn-Längsfasern, Ader-Kehlsack & dynamisches Fugenmoos:** Erfolgen gezielt im Phase-2-Hochmodell über die bereits lokal verifizierten Poly-Haven-CC0-Scans (`rock_boulder_cracked`, `marble_cliff_02`, `cliff_side`, `bark_platanus`, `brown_leather`, `mud_cracked_dry_03`, `mossy_rock`) inkl. Fall-3-Backen (`M_Spucker_Kopf` 2048 voll, `M_Spucker_Koerper` 1024 vorbereitet, geteilte 512er Detailkarten).

## Nachbau (mit gemeinsamer Rechnersperre)

```sh
flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/enemies/spucker/blockmodell.py -- --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" --out-repo "_bmad-output/3d-spucker/bilder" --mass-json "art-source/enemies/spucker/weg_b_massdaten.json"
```

## Nächster Schritt

**Warten auf Abnahme von Rev. 4 (Weg B) durch die 3D-Leitung.** Bei Freigabe startet unmittelbar Phase 2 (Hochmodell mit CC0-Scans → LOD0 ~75–95k Dreiecke mit echten tiefen Geometrierissen → Fall-3-Backs → neugerechnete Clips mit festen Füßen & Schrittmaß → HDRI-Prüfbilder & Rückimportprüfung).
