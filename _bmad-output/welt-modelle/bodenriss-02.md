# Bodenriss · 1 × 1 m Einzelprobe · Blau-Korrektur & Albedo-Nachweis (Stand 08)

Korrekturrunde nach der Gegenprüfung von [Stand 07](bodenriss-01.md) (alle vorherigen Prüfbilder bleiben als Vergleich erhalten).

[Übergabe und Nachbau](uebergabe.md) · [Vorheriger Stand 07](bodenriss-01.md) · [Messwerte](messwerte-bodenriss-02.json) · [Skript](../../art-source/world/werkstatt/bodenriss_probe.py) · [Quellen und KI](ki-und-assets.md#bodenriss-einzelprobe--blau-korrektur--02012027)

## Ursache des Blaustichs & Behebung

Die pixelweise Auswertung der gebackenen Farbkarte aus Stand 07 hat die Ursache eindeutig eingegrenzt:

1. **In der gebackenen Farbkarte (`FloorCrack_C.png`) war kein Himmelslicht und kein Blau enthalten** (`DIFFUSE` backt ausschließlich mit `pass_filter={"COLOR"}`). Im Staubbett lag der Mittelwert bei `(0,516 / 0,499 / 0,469)` mit `max(B − R) = −0,0431`.
2. **Der blaue Streifen im unteren Rissast und die kühlen Flecken am Knoten entstanden in der Prüfbeleuchtung:** Das verwendete `forest_grove_hdri.hdr` hat einen kräftig blauen Zenit-Himmel. Wo die tief stehende warme Sonne durch die senkrechte Bruchwand abgeschattet wurde, fiel im tiefen Riss fast nur blaues Zenitlicht auf das helle Staubbett und die glatten Abplatzflecken am Knoten (33.546 blaue Pixel in Stand 07 mit `B − R` bis `+0,157`).

**Änderungen in Stand 08:**
- **Prüfbeleuchtung:** `forest_grove_hdri.hdr` im Welthintergrund stark entsättigt (`Saturation = 0,18`) und warm getönt `(1,00 / 0,95 / 0,87)` – entsprechend dem warmen, dunstigen Innenhof-Tageslicht ohne blauen Himmelsschatten.
- **Unbeleuchteter Albedo-Nachweis (`Albedo-50cm`, `Albedo-2m`):** Reiner Emission-Shader auf `FloorCrack_C.png` mit `Standard`-Ansicht und Belichtung `0,0` (kein Licht, kein Schatten) als direkter Beweis, dass die Farbkarte frei von blauem Stich ist.
- **Abplatzungen am Knoten:** Die glatten, hell-grauen Randflecken wurden durch schmale, körnig-raue 3–6-mm-Kantenausbrüche ersetzt.
- **Streuung im Rissgrund:** Zusätzlich zu 78 abgestuft großen/farbigen Splittbrocken liegen nun **3 größere flache Plattenbruchstücke** (11–18 mm, direkt aus derselben Betonplatte) und **950 feine Krümel** im trockenen Staubbett.
- **Seitenfläche des 1 × 1 m Prüfblocks:** Die holzähnlich gestreckte Außenkante in `Farbe-2m` war nur der seitliche Abschluss des isolierten Prüfblocks; sie trägt jetzt eine saubere, matte Beton-Schnittfläche (im Spiel ohnehin durch Nachbarplatten verdeckt).

## Pixelmessung (Blau-Prüfung `B − R`, alle sichtbaren Pixel)

| Bild | Geprüfte Pixel | Mittelwert RGB | `max(B − R)` | `p99(B − R)` | Blaue Pixel (`B − R > 0,015`) |
|---|---|---|---|---|---|
| `Farbe-50cm` (Stand 08) | 1.821.600 | `(0,509 / 0,455 / 0,387)` | `+0,0039` | `−0,0510` | **0** *(Stand 07: 33.546)* |
| `Farbe-2m` (Stand 08) | 913.600 | `(0,507 / 0,450 / 0,380)` | `0,0000` | `−0,0667` | **0** |
| `Albedo-50cm` (ohne Licht) | 1.821.600 | `(0,426 / 0,393 / 0,351)` | `+0,0275` | `−0,0471` | 7 *(winzige Scan-Poren)* |
| `Albedo-2m` (ohne Licht) | 914.000 | `(0,414 / 0,380 / 0,337)` | `−0,0078` | `−0,0471` | **0** |

## Prüfbilder (1800 × 1012, Spielmodell LOD0)

| Ansicht | 50 cm (Nahaufnahme) | 2 m (Übersicht 1 × 1 m) |
|---|---|---|
| Farbe (Spielmodell, mit Licht) | ![Farbe 50 cm](pruefbilder/hoch-bodenriss2-Farbe-50cm.webp) | ![Farbe 2 m](pruefbilder/hoch-bodenriss2-Farbe-2m.webp) |
| Reine Farbkarte (Albedo, ohne Licht) | ![Albedo 50 cm](pruefbilder/hoch-bodenriss2-Albedo-50cm.webp) | ![Albedo 2 m](pruefbilder/hoch-bodenriss2-Albedo-2m.webp) |
| Grau (Spielmodell mit Normalenkarte) | ![Grau 50 cm](pruefbilder/hoch-bodenriss2-Grau-50cm.webp) | ![Grau 2 m](pruefbilder/hoch-bodenriss2-Grau-2m.webp) |
| Dreiecksnetz (Spielmodell) | ![Draht 50 cm](pruefbilder/hoch-bodenriss2-Draht-50cm.webp) | ![Draht 2 m](pruefbilder/hoch-bodenriss2-Draht-2m.webp) |

[Vergleich Hochmodell aus 50 cm (509.106 Dreiecke, ohne Texturen)](pruefbilder/hoch-bodenriss2-Hoch-50cm.webp) · [Vorheriger Stand 07](bodenriss-01.md)

## Messung & Rückimport

Alle Angaben aus [messwerte-bodenriss-02.json](messwerte-bodenriss-02.json). Die Blender-Hochdatei (`Bodenriss_Hoch.blend`), das FBX und die 1800 × 1012 Original-PNGs bleiben lokal gesichert.

| Kennzahl | Wert |
|---|---|
| Maße der Probe | 1,00 × 1,00 m |
| Hochmodell | 509.106 Dreiecke |
| Spielmodell (LOD0, exportiert & zurückgelesen) | 13.415 Dreiecke (FBX 407.100 Bytes) |
| Degenerierte UV-Dreiecke | 0 (alle UVs innerhalb `[0.002, 0.9875] × [0.014, 0.9859]`) |
| Gebackene Karten (2048 × 2048 PNG) | `FloorCrack_C.png` (4,12 MB), `FloorCrack_DX.png` (1,84 MB), `FloorCrack_ACTR.png` (2,86 MB) |
| Kachelnde Mikro-Detailkarte (512 × 512 PNG) | `StoneMicro_C.png` (418 KB), `StoneMicro_DX.png` (75 KB) |
