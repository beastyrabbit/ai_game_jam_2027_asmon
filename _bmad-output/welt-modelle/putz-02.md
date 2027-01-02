# Putz & Wandbruch · Korrekturrunde (Punkt 2, Stand 04)

Gezielte Korrekturrunde nach Mains Gegenprüfung von [Stand 03](putz-01.md) (alle vorherigen Prüfbilder bleiben als Vergleich erhalten).

[Übergabe und Nachbau](uebergabe.md) · [Vorheriger Stand 03](putz-01.md) · [Freigegebener Bodenriss](bodenriss-02.md) · [Messwerte](messwerte-putz-02.json) · [Skript](../../art-source/world/werkstatt/putz_probe.py) · [Gemeinsames Prüflicht](../../art-source/world/werkstatt/prueflicht.py) · [Quellen und KI](ki-und-assets.md#putz--und-wandbruch-einzelprobe--korrekturrunde-04--02012027)

## Umgesetzte Korrekturen (nach erneuter Fotostudie zu Putz-Bruchkanten & freigelegtem Mauerwerk)

1. **Echte 3D-Steine im Mauerwerkskern statt gemalter Fugen:** Versetzte Steinquader-Lagen (~13–19 cm × 9,5 cm) als echte 3D-Geometrie im Hoch- und Spielmodell, einzeln 5,5–10,5 mm aus einem tief zurückliegenden sandigen Mörtelbett hervortretend, mit abgerundeten/ausgebrochenen Kanten, leichter individueller Neigung, klar sichtbaren waagerechten und senkrechten Fugen sowie unterschiedlichen warmen Steinfarben.
2. **Organische Putz-Bruchkante statt Ausstechform:** Keine gleichmäßigen Bögen mit spitzen Zacken mehr – stattdessen lange gerade Schollenbrüche im Wechsel mit abgebröckelten Abschnitten, wechselnd schräge Bruchflächen, eine leicht hohl abgehobene Putzscholle rechts sowie ein feiner paralleler Ablöseriss ~2 cm hinter der Bruchkante.
3. **Unregelmäßige Haarrisse + unabhängiger Wandriss:** Kein symmetrischer Stern mehr, sondern wenige ungleich lange verzweigte Risse sowie ein durchgehender diagonaler Setzungsriss quer über die gesamte obere Wand.
4. **Rechtwinkliges Fugenkreuz komplett entfernt:** Durchgehend verputzte Kalk-Sandputz-Wand ohne Plattenraster.

## Pixelmessung (Blau-Prüfung `B − R`, alle sichtbaren Pixel)

| Bild | Geprüfte Pixel | Mittelwert RGB | `max(B − R)` | `p99(B − R)` | Blaue Pixel (`B − R > 0,015`) |
|---|---|---|---|---|---|
| `PlasterWall_C.png` (2K Albedo) | 4.194.304 | `(0,565 / 0,537 / 0,491)` | `−0,0039` | `−0,0510` | **0** |
| `Farbe-50cm` (mit Prüflicht) | 1.821.600 | `(0,417 / 0,369 / 0,305)` | `0,0000` | `−0,0314` | **0** |
| `Farbe-2m` (mit Prüflicht) | 1.118.943 | `(0,532 / 0,486 / 0,422)` | `0,0000` | `−0,0549` | **0** |
| `Farbe-Kombi-2m` (Wand + Boden) | 436.263 | `(0,528 / 0,476 / 0,407)` | `−0,0039` | `−0,0706` | **0** |
| `Albedo-50cm` (ohne Licht) | 1.821.600 | `(0,472 / 0,442 / 0,397)` | `−0,0118` | `−0,0471` | **0** |
| `Albedo-2m` (ohne Licht) | 1.119.243 | `(0,555 / 0,527 / 0,483)` | `−0,0275` | `−0,0510` | **0** |
| `Albedo-Kombi-2m` (ohne Licht) | 436.711 | `(0,497 / 0,466 / 0,423)` | `−0,0196` | `−0,0471` | **0** |

## Prüfbilder (1800 × 1012, Spielmodell LOD0)

### Putz direkt neben dem freigegebenen Boden (`bodenriss08`, gemeinsames Prüflicht)

| Farbe (Wand + Boden, gemeinsames Prüflicht) | Reine Farbkarte (Albedo, ohne Licht) |
|---|---|
| ![Kombi Farbe 2 m](pruefbilder/hoch-putz2-Farbe-Kombi-2m.webp) | ![Kombi Albedo 2 m](pruefbilder/hoch-putz2-Albedo-Kombi-2m.webp) |

| Grau (Normalenkarte) | Dreiecksnetz (Wand + Boden) |
|---|---|
| ![Kombi Grau 2 m](pruefbilder/hoch-putz2-Grau-Kombi-2m.webp) | ![Kombi Draht 2 m](pruefbilder/hoch-putz2-Draht-Kombi-2m.webp) |

### Einzelansichten Putzwand (50 cm Nahaufnahme & 2 m Übersicht)

| Ansicht | 50 cm (Nahaufnahme) | 2 m (Übersicht 1 × 1 m) |
|---|---|---|
| Farbe (Spielmodell) | ![Farbe 50 cm](pruefbilder/hoch-putz2-Farbe-50cm.webp) | ![Farbe 2 m](pruefbilder/hoch-putz2-Farbe-2m.webp) |
| Reine Farbkarte (Albedo, ohne Licht) | ![Albedo 50 cm](pruefbilder/hoch-putz2-Albedo-50cm.webp) | ![Albedo 2 m](pruefbilder/hoch-putz2-Albedo-2m.webp) |
| Grau (Spielmodell mit Normalenkarte) | ![Grau 50 cm](pruefbilder/hoch-putz2-Grau-50cm.webp) | ![Grau 2 m](pruefbilder/hoch-putz2-Grau-2m.webp) |
| Dreiecksnetz (Spielmodell) | ![Draht 50 cm](pruefbilder/hoch-putz2-Draht-50cm.webp) | ![Draht 2 m](pruefbilder/hoch-putz2-Draht-2m.webp) |

[Vergleich Hochmodell aus 50 cm (381.021 Dreiecke, ohne Texturen)](pruefbilder/hoch-putz2-Hoch-50cm.webp) · [Vorheriger Stand 03](putz-01.md)

## Messung & Rückimport

Alle Angaben aus [messwerte-putz-02.json](messwerte-putz-02.json). Hochmodell (`Putz_Hoch.blend`), FBX und die 13 Original-PNGs (1800 × 1012) bleiben lokal gesichert.

| Kennzahl | Wert |
|---|---|
| Maße der Probe | 1,00 × 1,00 m |
| Hochmodell | 381.021 Dreiecke |
| Spielmodell (LOD0, exportiert & zurückgelesen) | 17.882 Dreiecke (FBX 546.236 Bytes) |
| Degenerierte UV-Dreiecke | 0 (alle UVs innerhalb `[0.002, 0.985] × [0.014, 0.982]`) |
| Gebackene Karten (2048 × 2048 PNG) | `PlasterWall_C.png` (3,19 MB), `PlasterWall_DX.png` (4,78 MB), `PlasterWall_ACTR.png` (4,33 MB) |
| Kachelnde Sand-Detailkarte (512 × 512 PNG) | `PlasterSand_C.png` (486 KB), `PlasterSand_DX.png` (625 KB) |
