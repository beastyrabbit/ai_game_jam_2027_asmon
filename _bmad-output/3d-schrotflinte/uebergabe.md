# Schrotflinte („04 Schleuse“ / „Door Opener“) · Übergabe Phase 2 (Hochmodell, Spielnetz & 4K-PBR)

Stand: 2. Januar 2027 · Branch: `jam/3d-schrotflinte`  
Prüfstelle: **Jam: 3D-Leitung** · Zugehörige Unterlagen: [vorbereitung.md](vorbereitung.md) · [ki-und-assets.md](ki-und-assets.md) · [schleuse_v2_materialien.json](schleuse_v2_materialien.json) · [schleuse_v2_rueckimport.json](schleuse_v2_rueckimport.json)  
Skripte: [geometrie.py](../../art-source/weapons/schleuse_v2/geometrie.py) · [bauen_und_backen.py](../../art-source/weapons/schleuse_v2/bauen_und_backen.py)

## 1. Status & Ergebnis Phase 2

- **Stand:** Hochmodell (`111.908` Dreiecke), abgeleitetes Spielnetz (`51.396` Dreiecke vor / `51.382` Dreiecke nach FBX-Rückimport, voll im Budget `50.000–80.000`), sauberes UV-Layout (`0` flache UV-Dreiecke, `0` UVs außerhalb `0..1`), 4K-Hoch-auf-Spiel-PBR-Karten (`T_Schleuse_C`, `T_Schleuse_N` in DirectX `-Y`, `T_Schleuse_ORM`, `T_Schleuse_CT`), 8-Knochen-Rig mit exakten Clips (`Fire` 19 Bilder / `Reload` 73 Bilder), Leer-Szenen-FBX-Rückimportprüfung, direkte Panzerhandschuh-Abzugsbügel-Messung gegen `SK_Spare_A01_Gloves.fbx` sowie alle **9 Prüfbilder in voller Auflösung (1920 × 1080)** sind fertig und einzeln geprüft.
- **Unverändert gelassen:** `art-source/export/schleuse/` wurde **nicht** verändert (Export erfolgt erst nach Freigabe durch die 3D-Leitung). Alle 8 Knochen (`root`, `bolt`, `trigger`, `magazine`, `loops`, `sight`, `stock`, `bells`), 9 Meshes, 13 Sockets und Zeitmarken (`pump_travel_cm = 3,35 cm`) bleiben exakt erhalten.
- **Lokale Sicherung außerhalb des Repos:** Hochmodell/Spielnetz (`.blend`), 4K-PNG-Karten, lokale Test-FBXs (`SK_Schleuse_v2.fbx`, `AS_Schleuse_Fire.fbx`, `AS_Schleuse_Reload.fbx`) und unkomprimierte 1920×1080-PNG-Originale liegen unter `~/.local/share/down-comes-heaven/schrotflinte-v2/`.

## 2. Umsetzung aller 7 Auflagen (4× 3D-Leitung + 3× Main + `-6 cm`-Regel)

| # | Auflage (Quelle) | Umsetzung im Hoch- & Spielmodell (`geometrie.py` / `bauen_und_backen.py`) | Geprüft in |
| --- | --- | --- | --- |
| 1 | **Schwarzes Loch vorn am Magazinschacht schließen** (3D-Leitung) | Schacht vorn komplett geschlossen, innen tief gefaste Metallwanne + polierte Ladeklappen-Zunge (`SteelRaw`) ausgeformt, `0` Schnitt mit dem zurückfahrenden Pumpgriff. | [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp), [pump-hinten-hdri](bilder/schrotflinte-v2-pump-hinten-hdri.webp) |
| 2 | **Klötzigen Kolben & eckigen Pistolengriff ergonomisch runden** (3D-Leitung) | Organisch konturierter Kolben mit gerundetem Kolbenhals und Wangenauflage, gekrümmter Pistolengriff mit Fingerauflage, weichem Übergang zum Systemkasten und genarbter Gummieinlage statt Klotz/Bodenplatte. | [gesamt-hdri](bilder/schrotflinte-v2-gesamt-hdri.webp), [grau-ohne-normalen](bilder/schrotflinte-v2-grau-ohne-normalen.webp), [grau-links-ohne-normalen](bilder/schrotflinte-v2-grau-links-ohne-normalen.webp) |
| 3 | **Kult-Identität links: Siegel-Medaillon, tiefer Display-Rahmen, echte Torx-/Innensechskant-Schrauben** (3D-Leitung) | Rundes eingelassenes Kult-Siegel-Medaillon (gealtertes Messing auf dunkler Stahlschale mit 4 Mikronieten, passend zu `schrotflinte.webp`), tief gefaster 6-Schuss-Displayrahmen (`M_Ammo_Schleuse`, `Fill = 5/6`) und echte versenkte Torx-/Innensechskant-Schrauben als 3D-Geometrie. | [detail-50cm-links-hdri](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp), [grau-links-ohne-normalen](bilder/schrotflinte-v2-grau-links-ohne-normalen.webp) |
| 4 | **Hitzeschild-Topologie (reine Quads) & Verschluss-Innenleben** (3D-Leitung) | Gelochter Hitzeschild vollständig ohne Boolean-N-Gons als saubere Quad-Geometrie mit gebördelten Rändern aufgebaut (Laufrippe darunter auf `Z ≤ 8,12 cm` abgesenkt, kein schwarzer Streifen); im offenen Auswurffenster sitzen blanker Verschluss, Auszieherkralle mit Messing-Stift, Patronenkammer und Zuführrampe. | [draht](bilder/schrotflinte-v2-draht.webp), [pump-hinten-hdri](bilder/schrotflinte-v2-pump-hinten-hdri.webp) |
| 5 | **Große Gehäuse-Seitenflächen funktional beleben** (Main) | Vertikale Trennfugen, sauber gefaste Frästaschen, bündige Passstifte und plastisch modellierte WIG-Schweißnähte am vorderen Gehäuseabsatz und Abzugsbügelansatz — bereits im reinen Graubild ohne Normalenkarte klar lesbar. | [grau-ohne-normalen](bilder/schrotflinte-v2-grau-ohne-normalen.webp), [detail-50cm-links-hdri](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp), [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp) |
| 6 | **Pump-Vorderschaft-Rippen verfeinern & Griff-Abnutzung** (Main) | Ergonomisch gewölbter Pumpgriff mit weich auslaufenden, gerundeten Griffrippen (`weicher Auslauf`) und gezielter Handschuh-Politur strikt auf der realen Greifzone (`X = 20..30,5 cm`, abgestimmt auf Mains `-6 cm`-Grenze). | [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp), [pump-hinten-hdri](bilder/schrotflinte-v2-pump-hinten-hdri.webp) |
| 7 | **Abzugsbügel für Panzerhandschuh verstärken & gegen `SK_Spare_A01_Gloves` prüfen** (Main) | Kräftig gerundeter Bügel mit `6,80 × 4,97 cm` Innenöffnung (`3,20 cm` vor dem Abzug); direkte Messung gegen das reale `SK_Spare_A01_Gloves.fbx` (cm-Skala) bestätigt `+1,307 cm` Höhenreserve über `index_02_r` und `+0,300..+1,161 cm` Frontreserve für `index_03_r` (`fits_armored_glove: true`). | [schleuse_v2_rueckimport.json](schleuse_v2_rueckimport.json), [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp) |

## 3. Prüfbilder (volle Auflösung 1920 × 1080, WebP ohne Metadaten)

- **HDRI-Gesamt & Distanz:**
  - [Gesamt schräg rechts (HDRI)](bilder/schrotflinte-v2-gesamt-hdri.webp)
  - [Gesamt schräg links (HDRI: Kult-Siegel, Schutzblech, 12ga-Patronen, Breacher)](bilder/schrotflinte-v2-links-hdri.webp)
  - [2-m-Spielabstand (HDRI)](bilder/schrotflinte-v2-2m-hdri.webp)
- **HDRI-Nahaufnahmen (50 cm) & Mechanik:**
  - [50-cm-Detail rechts (HDRI: Auswurffenster, geschlossener Magazinschacht, Ladeklappe, Schweißnaht, Abzugsbügel)](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp)
  - [50-cm-Detail links (HDRI: Kult-Siegel-Medaillon, Torx-Schrauben, Frästaschen, Munitionsbalken, 12ga-Patronen)](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp)
  - [Pumpstellung ganz hinten `-3,35 cm` (HDRI: geöffneter Verschluss, Auszieherkralle, Patronenkammer, Action Bars)](bilder/schrotflinte-v2-pump-hinten-hdri.webp)
- **Geometrie- und Topologie-Nachweis (OHNE Normalenkarte):**
  - [Graubild rechts ohne Normalenkarte](bilder/schrotflinte-v2-grau-ohne-normalen.webp)
  - [Graubild links ohne Normalenkarte](bilder/schrotflinte-v2-grau-links-ohne-normalen.webp)
  - [Gitternetz Spielmodell (inkl. Quad-Hitzeschild)](bilder/schrotflinte-v2-draht.webp)

## 4. Messwerte & FBX-Rückimportprüfung (`schleuse_v2_rueckimport.json`)

| Prüfung | Messwert | Vorgabe | Urteil |
| --- | --- | --- | --- |
| Dreiecke Hochmodell / Spielmodell / FBX-Rückimport | `111.908` / `51.396` / **`51.382`** (`Body 30.068`, `Bolt 5.544`, `Loops 5.512`, `Bells 3.966`, `Stock 3.664`, `Sight 1.396`, `Magazine 1.008`, `Trigger 220`, `Ammo 4`) | `50.000–80.000` Dreiecke | OK |
| UV-Audit (Quelle & FBX-Rückimport) | `0` flache UV-Dreiecke, `0` OOB-UVs, Atlas-Fläche `44,42 %` | `0` flache UV-Dreiecke, `0` OOB | OK |
| Außenmaße UE (`ue_bounds_cm`) | `min [-33,64; -5,145; -11,12]`, `max [51,00; 4,779; 11,04]`, Größe **`84,64 × 9,92 × 22,16 cm`** | innerhalb `pickup_collision` | OK (`true`) |
| Repetierweg-Prüfung (`bolt`, 25 Stellungen `0..-3,35 cm`) | **`0` Überschneidungen** (`pump_overlaps: {}`), Vorderschaft hinten `15,40 → 12,05 cm` (`+0,33 cm` zur Kassette) | 0 Überschneidungen | OK |
| Panzerhandschuh-Abzugsbügel (`SK_Spare_A01_Gloves.fbx`) | Innen `6,80 × 4,97 cm` (`3,20 cm` vor Abzug) vs. `index_02_r` (`2,805 × 3,663 cm`) & `index_03_r` (`2,039 × 2,900 cm`) → `+1,307 cm` Höhe, `+0,300..+1,161 cm` Front | Freigängig mit Panzerhandschuh | OK (`true`) |
| FBX-Rückimport (leere Blender-Szene) | `SK_Schleuse_v2.fbx` `1.668.556` Bytes (`1,59 MB`), `8` Knochen (exakte Hierarchie), `9` Meshes, `8` Materialplätze, **`0` eingebettete Bildpfade** | Sauberer Rückimport ohne Pfade | OK |
| Animations-Rückimport (`Fire` / `Reload`) | `Fire`: `19` Bilder (`bolt_min_x = -3,3349 cm`, `77 KB`); `Reload`: `73` Bilder (`bolt_min_x = -3,3201 cm`, `99 KB`) | Exakte Zeitmarken & `-3,35 cm` Hub | OK |

## 5. Werkstoff- und Vorlagenvergleich (`schleuse_v2_materialien.json`, Helldivers 2 & 26 Fotos)

| Werkstoff | Gemessene 4K-Werte (Rauheit / Metall / AO) | Vergleich zu 26 Fotos & Helldivers 2 |
| --- | --- | --- |
| `M_Schleuse_SteelDark` (Systemkasten, Läufe, Hitzeschild, Breacher) | `R = 0,531` · `M = 0,784` · `AO = 0,347` | Ruhiger matt parkerisierter Waffenstahl ohne Spiegelglanz; blanker Kantenabrieb an Breacher-Zähnen und Fasen, Schmauch-/Hitzezone vorn an der Mündung. |
| `M_Schleuse_SteelRaw` (Verschluss, Auszieher, Action Bars, Ladeklappe, Abzug) | `R = 0,284` · `M = 0,877` · `AO = 0,433` | Heller längsgebürsteter Funktionsstahl mit gezieltem dunklem Ölfilm in den Führungsnuten — wirft im HDRI genau wie auf den Referenzfotos (Nr. 03, 09, 22, 26) die kühlen Reflexe im Auswurffenster. |
| `M_Schleuse_PlateIvory` (helle Keramik-Schutzbleche, Wangenauflage) | `R = 0,668` · `M = 0,042` · `AO = 0,516` | Warmes mattes Elfenbein im Stil von Spare A01 und Sturmgewehr; >95 % strikt nichtmetallisch (`M = 0`), feine Grundierungs-/Stahlabplatzer nur an echten 3D-Fasen und Senkungen. |
| `M_Schleuse_Polymer` (Pumpgriff, Kolben, Griffkern, Kassettenschuh) | `R = 0,739` · `M = 0,000` · `AO = 0,614` | Tiefmattes faserverstärktes Anthrazit ohne Metallglanz; gezielte leichte Handschuh-Politur nur auf der realen Griffzone (`X = 20..30,5 cm`) und am Pistolengriff. |
| `M_Schleuse_Rubber` (belüftete Schaftkappe, Griff-Einlagen) | `R = 0,878` · `M = 0,000` · `AO = 0,450` | Sehr stumpfes Tiefschwarz-Gummi, klar vom härteren Polymer-Kolben und vom Stahl getrennt. |
| `M_Schleuse_Brass` (Kult-Siegel-Emblem, Patronenböden, Laufklemmen-Ringe, Charm-Öse) | `R = 0,431` · `M = 0,796` · `AO = 0,381` | Gedämpftes gealtertes Messing mit dunkler Patina in den Vertiefungen des Kult-Siegels und an den Patronenböden. |
| `M_Schleuse_ShellRed` (5× Reserve-12ga-Patronen & Kassetten-Indikator) | `R = 0,579` · `M = 0,000` · `AO = 0,374` | Gedecktes mattes Signalrot mit feiner Längsrippung (Referenzfoto Nr. 11), strikt nichtmetallisch. |
| `M_Ammo_Schleuse` (Munitionsbalken) | `Fill = 5/6` (`UV0.x < Fill`), emissiv hinter tiefem Rahmen | 6 sauber getrennte Segmente beidseitig im vertieften Rahmen, sofort ablesbar. |

## 6. Offen benannte Restschwächen (ehrlicher Befund vor Übergabe)

1. **Schmale Bake-Kantenringe um einzelne Senkschrauben auf `PlateIvory` (`detail-50cm-links-hdri`, `detail-50cm-rechts-hdri`):** An den steilen Senkstufen der 4 größeren Torx-Schrauben im hellen Schutzblech entstehen im 50-cm-Nahbild schmale Kantenringe aus der direkten Hoch-auf-Spiel-Projektion (bei 2 m nicht mehr sichtbar). Bei Bedarf ließen sich diese über einen separaten Cage-Bake noch weiter beruhigen.
2. **Wangenauflage auf dem Kolben etwas stärker angeschliffen als die Seitenbleche (`gesamt-hdri`, `2m-hdri`):** Durch die enge Krümmung der oberen Wangenauflage greift die Normalen-Fasen-Maske dort etwas breiter als auf den planen Seitenblechen, sodass die obere Kante im Streiflicht leicht glänzender wirkt als das übrige Elfenbein.
3. **Engine-Detailkarten & 2K-Packbudget in Unreal 5.9 stehen noch aus:** Der 4K-Atlas nutzt `44,4 %` Fläche (konservativer Sicherheitsabstand zwischen allen 8 Baugruppen); im finalen Unreal-Import sollen die in `schleuse_v2_materialien.json` vorgeplanten kachelbaren Mikro-Detailkarten zugeschaltet und die gepackte Asset-Größe bei 2K-Import (`≤ 8 MB`) gemessen werden.
4. **Dynamische Zielhaltung mit Panzerhandschuh noch nicht live im Spiel geprüft:** Der Abzugsbügel wurde direkt gegen `SK_Spare_A01_Gloves.fbx` gemessen (`fits_armored_glove: true`) und die Greifzone bis `-6 cm` ist frei; wegen der gewölbten ergonomischen Pumprippen liegt die Vorderschaft-Oberfläche `0,33 cm` an `Foregrip_L` bzw. `0,38 cm` bei `-6 cm` neben dem unveränderten Socket. Die finale Hand-/Finger-Passung im Anschlag und beim aktiven Repetieren muss nach Freigabe zusammen mit der C++-Zielhaltung geprüft werden.

## 7. Nächster Schritt

Warten auf Sichtprüfung und Freigabe der **3D-Leitung** für Phase 2. Erst nach ausdrücklicher Freigabe: finaler Export nach `art-source/export/schleuse/` (`SK_Schleuse.fbx`, `AS_Schleuse_Fire.fbx`, `AS_Schleuse_Reload.fbx`, 2K/4K-Texturen nach Vorgabe, unveränderte `Schleuse.json` / `checks.json`-Abgleich) und Übergabe an den Spiel-Import.
