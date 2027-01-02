# Spucker (Käfer A4 / Beetle Spitter) · KI und Assets

Laufendes Protokoll für den spezialisierten 3D-Thread **Spucker** (`jam/3d-spucker`) für *Down Comes Heaven* (Asmongold's AI Game Jam 2027).

## Eingesetzte KI-Werkzeuge und Software

| Werkzeug / Modell | Verwendung | Zeitraum |
| --- | --- | --- |
| **Google Gemini Neon (High)** (über Antigravity in T3 Code) | Auswertung der Fotostudie, Anatomie-, Maß-, Material- und Budgetplanung, Erstellung des prozeduralen Blender-Python-Skripts für das Phase-1-Blockmodell (`art-source/enemies/spucker/blockmodell.py`), Sichtprüfung der Prüfbilder und Übergabedokumentation. | seit 2027-01-02 |
| **Blender 5.3.1** (GPLv3, lokal) | Erzeugung des Blockmodells, Skelett-/Extremposenprüfung und Rendering der Grau- und Draht-Prüfbilder. | seit 2027-01-02 |
| **Python 3 / NumPy / Pillow** (lokal) | Prozedurale Geometrie- und Vektorberechnung innerhalb von Blender sowie WebP-Konvertierung der Prüfbilder. | seit 2027-01-02 |

## Projektinterne Vorlagen (bereits im Repo dokumentiert)

- `_bmad-output/concept-art-figuren/3d/a4/vorlage.webp` und `prompt.txt`: verbindliche Gestaltvorlage für Käfer A4 (Trichter / Spucker).
- `origin/jam/modelle:art-source/export/beetle_spitter/Beetle_Spitter.json` sowie `art-source/beetles/runner.py`, `variants.py`, `motion.py`: Referenz für die unveränderten 51 Knochen, 8 Abtrennteile, 11 Clips, Maße und Zeitmarken. Bestehende Exporte unter `art-source/export/beetle_spitter/` werden in Phase 1 nicht verändert.

## Fotostudie (nur angesehen, niemals gespeichert, hochgeladen oder nachgezeichnet)

Über 30 echte Naturfotos auf Wikimedia Commons am 2027-01-02 direkt im Browser betrachtet und ausgewertet (keine Dateien ins Repo oder lokal übernommen):

### 1. Schwere Nashorn-, Herkules- und Laufkäfer (Körperbau, Chitin, Beingelenke)
- https://commons.wikimedia.org/wiki/File:Oryctes_nasicornis_male_2012_G1.jpg
- https://commons.wikimedia.org/wiki/File:Oryctes_nasicornis_male_2011_G1.jpg
- https://commons.wikimedia.org/wiki/File:Oryctes_nasicornis-002.jpg
- https://commons.wikimedia.org/wiki/File:Oryctes_nasicornis_289369070.jpg
- https://commons.wikimedia.org/wiki/File:Dynastes_hercules_ecuatorianus_MHNT.jpg
- https://commons.wikimedia.org/wiki/File:Dynastes_hercules_(female).jpg
- https://commons.wikimedia.org/wiki/File:Carabus_glabratus.jpg
- https://commons.wikimedia.org/wiki/File:Carabus_intricatus_(Linnaeus,_1761).png
- https://commons.wikimedia.org/wiki/File:Carabus_arcensis.jpg
- https://commons.wikimedia.org/wiki/File:Carabus_hortensis_Linnaeus,_1758.png

### 2. Geäderte Fächer-/Blattfühler
- https://commons.wikimedia.org/wiki/File:Antenna_flabellate.jpg
- https://commons.wikimedia.org/wiki/File:Maik%C3%A4fer_Sandhausenerduenen_23052021.jpg

### 3. Geschichteter, rissiger Kalkstein und Moos in feuchten Fugen
- https://commons.wikimedia.org/wiki/File:Limestone_strata_-_geograph.org.uk_-_2540067.jpg
- https://commons.wikimedia.org/wiki/File:Limestone_strata_-_geograph.org.uk_-_2540123.jpg
- https://commons.wikimedia.org/wiki/File:Matkatamiba_Syncline_Muav_Limestone_Grand_Canyon_USGS_CF14.jpg
- https://commons.wikimedia.org/wiki/File:Tilted_strata_in_the_Carboniferous_Limestones_of_the_Great_Orme_-_geograph.org.uk_-_594437.jpg
- https://commons.wikimedia.org/wiki/File:Limestone_pavement_on_Rantree_Moss_-_geograph.org.uk_-_4941174.jpg
- https://commons.wikimedia.org/wiki/File:Limestone_pavement_on_Rantree_Moss_-_geograph.org.uk_-_4397026.jpg
- https://commons.wikimedia.org/wiki/File:Limestone_pavement,_Harry_Hallam%27s_Moss_-_geograph.org.uk_-_3181415.jpg
- https://commons.wikimedia.org/wiki/File:Limestone_pavement_on_Ewes_Top_Moss_-_geograph.org.uk_-_4941171.jpg
- https://commons.wikimedia.org/wiki/File:Berdorf_(LU),_Werschrummschloeff_--_2015_--_6266-70.jpg

### 4. Aufgeblähte durchscheinende Kehlsäcke (Amphibien und Fregattvögel)
- https://commons.wikimedia.org/wiki/File:Hyla_cinerea_-_distended_vocal_sac.jpg
- https://commons.wikimedia.org/wiki/File:Hyla_cinerea_sac_full.jpg
- https://commons.wikimedia.org/wiki/File:Hyla_gratiosa_male_calling.JPG
- https://commons.wikimedia.org/wiki/File:HylaArborea-CallingMale.jpg
- https://commons.wikimedia.org/wiki/File:HylaArboreaCallingMale2.jpg
- https://commons.wikimedia.org/wiki/File:Pool_frog_croaking_in_a_pond.jpg
- https://commons.wikimedia.org/wiki/File:Fregata_magnificens1.jpg
- https://commons.wikimedia.org/wiki/File:Fregata_magnificens.JPG
- https://commons.wikimedia.org/wiki/File:Fregata_magnificens_at_Punta_Sal_Per%C3%BA.jpg

### 5. Organische gerippte Trichter- und Hornmündungen
- https://commons.wikimedia.org/wiki/File:Craterellus_cornucopioides_Eestis.JPG
- https://commons.wikimedia.org/wiki/File:Herbsttrompete_Craterellus_cornucopioides.jpg
- https://commons.wikimedia.org/wiki/File:Black_trumpet_Craterellus_cornucopioides.jpg
- https://commons.wikimedia.org/wiki/File:Craterellus_cornucopioides_JPG1.jpg
- https://commons.wikimedia.org/wiki/File:Craterellus_cornucopioides_03.jpg

## Ausgewertete Anleitungen und Fachnotizen

- Interne Wissensbasis (`jam/3d-leitung`): `wissen/chitin.md`, `wissen/backen.md`, `wissen/detailkarten.md`, `gegnergroesse.md`.
- Fachanleitungen zu geschichtetem Kalkstein-Sculpting (harte Schichtstufen, Querbrüche und Fugenmoos über Cavity-/Slope-Masken), getrenntem Blockout überlappender Insekten-Chitinplatten sowie Unreal-Engine-5-Subsurface-Scattering für dünne gedehnte Kehlsack-Membranen (Epic Games Dokumentation zu Detailtexturen & Subsurface/Substrate).

## CC0-Scan-Kandidaten für Phase 2 (noch NICHT heruntergeladen oder im Repo)

Alle gelisteten Kandidaten stehen unter **CC0 1.0 Public Domain** und sind für die Hochmodell-Verschiebung (groß/mittel/fein) sowie gemeinsame Detailkarten in Phase 2 vorgemerkt:

| Kandidat | Quelle | URL | Lizenz | Geplanter Einsatz (Phase 2) |
| --- | --- | --- | --- | --- |
| `rock_boulder_cracked` | Poly Haven | https://polyhaven.com/a/rock_boulder_cracked | CC0-1.0 | Haupt-Kalksteinbruch & grobe Risse der Rücken-/Beinplatten (bereits im Läufer-Satz bewährt) |
| `marble_cliff_02` | Poly Haven | https://polyhaven.com/a/marble_cliff_02 | CC0-1.0 | Sedimentäre Schichtkanten & abgetreppte Kalkstein-Absätze an Flügelplatten |
| `cliff_side` | Poly Haven | https://polyhaven.com/a/cliff_side | CC0-1.0 | Tief verwitterte Schichtstufen & Untergriffe der großen Rückenpanzer |
| `sandstone_cracks` | Poly Haven | https://polyhaven.com/a/sandstone_cracks | CC0-1.0 | Feine Trocknungs- und Spannungsrisse auf kalkigen Deckflächen |
| `mossy_rock` / `lichen_rock` | Poly Haven | https://polyhaven.com/a/mossy_rock | CC0-1.0 | Fugenmoos-Struktur & feine Flechten-Mikrodetails (nur Maske/Normal/Roughness) |
| `bark_platanus` | Poly Haven | https://polyhaven.com/a/bark_platanus | CC0-1.0 | Organische Längsfaserung der Hornmündung & schuppige Übergänge |
| `mud_cracked_dry_03` | Poly Haven | https://polyhaven.com/a/mud_cracked_dry_03 | CC0-1.0 | Feine Kalk-Abplatzungen an stark abgeriebenen Beinmanschetten |
| `brown_leather` | Poly Haven | https://polyhaven.com/a/brown_leather | CC0-1.0 | Falten- und Porenstruktur der weichen Gelenkhaut und Kehlsack-Wurzel |
| `rock_07` / `lambis_shell` (3D-Scans) | Poly Haven | https://polyhaven.com/a/rock_07 | CC0-1.0 | Organische Schichtkanten-Referenz / Bruchprofil-Stempel im Hochmodell |
| `Rock063` / `Rock064` | ambientCG | https://ambientcg.com/view?id=Rock063 | CC0-1.0 | Alternativer verwitterter Kalkfels-Displacement-Scan für grobe Kantenbrüche |
| `Moss002` | ambientCG | https://ambientcg.com/view?id=Moss002 | CC0-1.0 | Kachelnde 512px-Detailkarte für dynamisches Fugenmoos (matt, feine Polster) |
| `Leather037` | ambientCG | https://ambientcg.com/view?id=Leather037 | CC0-1.0 | Feine Falten-/Poren-Detailkarte für dunkle Gelenkhäute und Kehlsack-Ansatz |
