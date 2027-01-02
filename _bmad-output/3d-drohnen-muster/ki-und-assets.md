# Drohnen-Muster · KI, Vorlagen und Assets

## KI- und Werkzeugeinsatz (Phase 1 · 2. Januar 2027)

- **Google Gemini Neon (High)** über Antigravity in T3 Code für die Auswertung der bestehenden Drohnenspezifikationen (`jam/drohnen`), die Durchführung und Dokumentation der Fotostudie, die Erstellung des Aufbau-, Variations- und 10-MB-Materialplans (`vorbereitung.md`), das Python/Blender-Skript für die Realismus-Blockmodelle (`art-source/drones_v2/blockmodelle.py`), die Bildprüfung der Grau- und Drahtvorschauen sowie die Übergabedokumentation (`uebergabe.md`).
- **Lokale Software:** Blender 5.3.1 (Python, BMesh, Workbench/Cycles über die gemeinsame Render-Sperre), Python 3, Pillow 13 (Zusammenschnitt/WebP-Export), Git und Gitleaks (Geheimnis- und Pfadprüfung vor Push).
- **Projektinterne Vorgängerstände (nur gelesen, unverändert):** `jam/drohnen` (`_bmad-output/drohnen/uebergabe.md`, `flotte.md`, `antriebe.md`, `baukasten.md`, `waffenschuh.md`, `watchbill.md` sowie die sechs JSON-Teilelisten und `PatienceFit.json` unter `art-source/export/drones/`), `jam/3d-leitung` (`wissen/metall.md`, `wissen/backen.md`, `wissen/detailkarten.md`), `_bmad-output/technik/qualitaet-modelle.md` und `AGENTS.md`. Keine bestehenden Dateien unter `art-source/export/drones/` wurden verändert.
- **Keine Fremdassets, keine Bildgenerierung:** In Phase 1 wurden keine fremden 3D-Modelle, keine fremden Texturen, keine Bildgenerierung und keine Live-KI-Tests verwendet. Alle 29 Referenzfotos unten wurden ausschließlich angesehen und ausgewertet — keine fremden Bilder wurden gespeichert, hochgeladen oder nachgezeichnet.
- **Geplante CC0-Scans für Phase 2 (Hochmodell/Material):** Für feine Oberflächenstrukturen (Keramik-/Lackkorn, Gussmetall, Bürstspuren, Staub/Schlamm) sind in Phase 2 ausschließlich CC0-Karten (z. B. Poly Haven oder ambientCG) vorgesehen; jede genutzte Karte wird bei Aufnahme mit direktem Link und Lizenz hier nachgetragen.

## Fotostudie (29 verifizierte Echtfotos · nur angesehen)

Alle Links verweisen auf verifizierte Einzeldateien auf Wikimedia Commons (Public Domain, CC0, CC BY oder CC BY-SA). Die Bilder dienten ausschließlich der Sichtprüfung von Konstruktion, Proportionen, Lagern, Optik und Alterung.

### 1. Echte Militär-UAVs (4 Fotos)

1. [First MQ-9 Reaper at Creech AFB 2007](https://commons.wikimedia.org/wiki/File:First_MQ-9_Reaper_at_Creech_AFB_2007.jpg) (3000 × 1993, Public Domain) — Rumpfschalen-Trennung, Wartungsklappen, Sensor-Turm unter dem Bug, Fahrwerkseinzug.
2. [Northrop Grumman MQ-8C Fire Scout on display (2015)](https://commons.wikimedia.org/wiki/File:Northrop_Grumman_MQ-8C_Fire_Scout_on_display_at_the_2015_Australian_International_Airshow.jpg) (3264 × 2448, CC BY-SA 3.0) — Militärische Rumpfpaneele, Nietenreihen, Kufenfahrwerk mit Querträgern, Antennenblätter.
3. [MQ-8C Fire Scout flying over Webster Field Annex](https://commons.wikimedia.org/wiki/File:MQ-8C_Fire_Scout_flying_over_Webster_Field_Annex.jpg) (1426 × 876, Public Domain) — Silhouette im Flug, Unterrumpf-Sensoren, Verkleidungsübergänge.
4. [Northrop Grumman MQ-8B Fire Scout](https://commons.wikimedia.org/wiki/File:Northrop_Gumman_MQ-8B_Fire_Scout_(210475948).jpg) (1200 × 1600, CC BY-SA 2.0) — Kompakte UAV-Rumpfgeometrie, Lüftungsschlitze, Kufenanschlüsse.

### 2. Luftfahrt-Vektordüsen und Schubklappen (5 Fotos)

5. [F-35B Exhaust Nozzle Left Rear View (MCAS Iwakuni 2018)](https://commons.wikimedia.org/wiki/File:U.S._Marine_Corps_F-35B_Lightning_II(169164)_of_VMFA-121_exhaust_nozzle_left_rear_view_at_MCAS_Iwakuni_May_5,_2018_03.jpg) (5568 × 3712, CC BY-SA 4.0) — Mehrlagige, gezackte Hitzeschutzklappen, Gelenkringe, Übergang von Keramik-/Lackhülle auf dunkles Hitzemetall.
6. [F-35B Exhaust Nozzle Behind View (MCAS Iwakuni 2018)](https://commons.wikimedia.org/wiki/File:U.S._Marine_Corps_F-35B_Lightning_II(169164)_of_VMFA-121_exhaust_nozzle_behind_view_at_MCAS_Iwakuni_May_5,_2018.jpg) (5568 × 3712, CC BY-SA 4.0) — Innenauskleidung der Düse, Schuppenüberlappung, tiefe Schattenfugen.
7. [F-35B IPP Exhaust Behind View (MCAS Iwakuni 2018)](https://commons.wikimedia.org/wiki/File:U.S._Marine_Corps_F-35B_Lightning_II(169164)_of_VMFA-121_IPP_exhaust_behind_view_at_MCAS_Iwakuni_May_5,_2018.jpg) (5568 × 3712, CC BY-SA 4.0) — Kompakte Nebenauslässe mit tief eingelassenen Lamellen und Rußfahne.
8. [F-22 Raptor Exhaust Nozzle Close-up](https://commons.wikimedia.org/wiki/File:F-22_Raptor_Provides_Refuge_for_Honey_Bees_160611-F-VT953-382.jpg) (4608 × 3456, Public Domain) — Rechteckige 2D-Schubvektorklappen, seitliche Lagerbacken, dicke Wandstärken der Schubschaufeln.
9. [F-15 Eagle Nozzle Details](https://commons.wikimedia.org/wiki/File:F-15_Eagle_nozzle_details.jpg) (3456 × 2304, CC BY-SA 2.0) — Offenliegende Aktuatorstangen, Gelenkgabeln, Schubklappen-Mechanik und Schmierstellen.

### 3. Mechanische Gelenklager, Federbeine und Aktuatoren (4 Fotos)

10. [Oleo Trailing Link Main Landing Gear](https://commons.wikimedia.org/wiki/File:Oleo_trailing_link_main_landing_gear.JPG) (2592 × 3888, CC0) — Geschmiedete Schwinge, verchromte Kolbenstange, Bolzenlager, Hydraulikleitung mit Schellen.
11. [Oleo Torque Link Main Landing Gear](https://commons.wikimedia.org/wiki/File:Oleo_torque_link_main_landing_gear.JPG) (2592 × 3888, CC0) — Knicklenker (Scissors/Torque Links), Gabelköpfe, Schmiernippel und Staubmanschetten.
12. [USS Nimitz Trailing-Edge Flap Actuator Test](https://commons.wikimedia.org/wiki/File:US_Navy_090930-N-3038W-030_Aviation_Structural_Mechanic_2nd_Class_Aaron_Morrison_prepares_to_test_a_trailing_edge_flap_actuator_in_the_hydraulics_shop_aboard_the_aircraft_carrier_USS_Nimitz_(CVN_68).jpg) (4288 × 2848, Public Domain) — Gefräster Klappenaktuator, Hydraulikanschlüsse, Verschraubungen und Lageraugen.
13. [Double-Acting Hydraulic Valve Actuator](https://commons.wikimedia.org/wiki/File:Hydraulic_valve_actuator_with_solar_panels.jpg) (3024 × 4032, CC BY-SA 4.0) — Schwerer Industrie-Hydraulikzylinder mit Flanschschrauben, Gehäusekasten und Zugankern (Vorlage für Towlines Hubkammern).

### 4. Optische Sensortürme mit Glasfassung und Blendschutz (4 Fotos)

14. [JMSDF MCH-101 (8655) FLIR Turret Right Side](https://commons.wikimedia.org/wiki/File:JMSDF_MCH-101(8655)_FLIR_turret_unit_right_side_view_at_MCAS_Iwakuni_May_5,_2018.jpg) (5568 × 3712, CC BY-SA 4.0) — Zweistufiges Kardangehäuse, tief versenkte Optikfenster, geschraubter Fassungsring, Kabeldurchführung.
15. [JMSDF MCH-101 (8655) FLIR Turret Right Rear](https://commons.wikimedia.org/wiki/File:JMSDF_MCH-101(8655)_FLIR_turret_unit_right_rear_view_at_MCAS_Iwakuni_May_5,_2018.jpg) (5568 × 3712, CC BY-SA 4.0) — Rückseitige Kühlrippen, Schwingungsdämpfer an der Aufhängung, Wartungsdeckel.
16. [JMSDF MCH-101 (8651) FLIR Turret Right Side](https://commons.wikimedia.org/wiki/File:JMSDF_MCH-101(8651)_FLIR_turret_unit_right_side_view_at_MCAS_Iwakuni_May_5,_2018.jpg) (5568 × 3712, CC BY-SA 4.0) — Vergleich verschiedener Optikfenster und matter Antireflex-Blenden.
17. [US Navy MH-60S Knighthawk FLIR Turret Right Rear](https://commons.wikimedia.org/wiki/File:U.S.NAVY_MH-60S_Knighthawk(NF622,_168396)_of_HSC-12_FLIR_turret_right_rear_view_at_MCAS_Iwakuni_May_5,_2019.jpg) (5568 × 3712, CC BY-SA 4.0) — Pylon-Übergang am Rumpf, gepanzerte Kabeltülle, Befestigungsflansch.

### 5. Industrielle Seilwinden, Lastgeschirr und Kufen (4 Fotos)

18. [UH-1D Rescue Hoist Generator](https://commons.wikimedia.org/wiki/File:Generator_that_powers_the_rescue_hoist_on_the_UH-1D_medevac_helicopter.jpg) (1432 × 1109, Public Domain) — Kompakte Antriebs- und Windeneinheit mit Schutzrahmen und Bolzenaufnahme.
19. [Bell UH-1H Iroquois Skids](https://commons.wikimedia.org/wiki/File:Bell_UH-1H_Iroquois_(3773534128).jpg) (2288 × 1712, CC BY 2.0) — Rohr-Kufenfahrwerk, geschmiedete Quertraversen, Boden-Schleifschuhe und Schellen.
20. [Mi-17 Sling Load Cargo](https://commons.wikimedia.org/wiki/File:Sling_load_cargo_(14465375472).jpg) (4256 × 2832, Public Domain) — Lastgeschirr mit Schäkel, Anschlagösen und gestrafften Seilen unter Last.
21. [Royal Australian Navy S-70B Cargo Sling](https://commons.wikimedia.org/wiki/File:Sailors_attach_a_cargo_sling_to_a_Royal_Australian_Navy_S-70B_Seahawk_helicopter.jpg) (1680 × 1164, Public Domain) — Schwerer Lasthaken, Wirbelschäkel und Unterrumpf-Auslösemechanik.

### 6. Abgenutztes militärisches Beige auf Metall und Keramik (4 Fotos)

22. [M1 Abrams Desert Shield](https://commons.wikimedia.org/wiki/File:U.S_Army_M1_Abrams_105_mm_rounds_laid_out_Desert_Shield.jpg) (2800 × 1880, Public Domain) — Mattes, kreidiges Wüstenbeige (CARC), Schattenfugen an Luken, dunkler Abrieb an Griffkanten.
23. [M1A1 Abrams Operation Desert Storm](https://commons.wikimedia.org/wiki/File:United_States_Army_M1A1_Abrams_tank_deployed_during_Operation_Desert_Storm.jpg) (2830 × 1870, Public Domain) — Staubablagerung von oben, Schmutz in Vertiefungen, abgenutzte Panzerkanten und Markierungen.
24. [M1 Abrams Exercise Bright Star 89](https://commons.wikimedia.org/wiki/File:An_M-1_Abrams_main_battle_tank_moves_across_the_desert_during_exercise_Bright_Star_%2789_-_DPLA_-_21d03eccc4fd25d0a65efcaff34f4046.jpeg) (2850 × 1900, Public Domain) — Starke Kontraste zwischen mattem Sandbeige, blank geriebenen Stahlkanten und dunklem Ruß.
25. [M1A1 Abrams in Formation](https://commons.wikimedia.org/wiki/File:Abrams_in_formation.jpg) (2790 × 1860, Public Domain) — Fernwirkung von mattem Militärbeige unter hartem Sonnenlicht ohne Plastikglanz.

### 7. Hitzeanlauffarben, Ruß und Ölspuren an Düsen (4 Fotos)

26. [F-16 Falcon Exhaust Inspection](https://commons.wikimedia.org/wiki/File:F-16_Falcon_exhaust_inspection.jpg) (2400 × 1920, Public Domain) — Verfärbung der Düsenblätter, Kontrast zwischen äußerer Titan-Haut und rußiger Innenkeramik.
27. [F-16 Engine Exhaust Nozzle Spangdahlem](https://commons.wikimedia.org/wiki/File:Romanian_air_force_members_examine_an_F-16_Fighting_Falcon_aircraft_engine_exhaust_nozzle_during_a_familiarization_tour_at_Spangdahlem_Air_Base,_Germany,_March_25,_2014_140325-F-NJ596-110.jpg) (3000 × 2092, Public Domain) — Überlappende Primär-/Sekundärklappen, Schmierölspuren an den Scharnierstangen, leichte Hitze-Bläuung.
28. [F-16 Exhaust Close-up](https://commons.wikimedia.org/wiki/File:F-16_Exhaust.JPG) (3176 × 2736, CC BY-SA 4.0) — Scharfe Fugen zwischen den Schubblättern, metallische Rauheitswechsel zwischen geschliffenen Gleitflächen und mattem Abbrand.
29. [SR-71 Exhaust Nozzle](https://commons.wikimedia.org/wiki/File:Sr-71_exhaust_nozzle.jpg) (800 × 600, CC BY-SA 2.0) — Starke thermische Anlauffarben (Strohgelb, Braun, Violett, Blau) auf hochtemperaturbelastetem Titan.

## Konsultierte Fachanleitungen (Hard-Surface, Backen, PBR)

- [Blender Manual — Bevel Modifier](https://docs.blender.org/manual/en/latest/modeling/modifiers/generate/bevel.html) — Fasenbreiten, Profil-Kontrolle und saubere Kantenübergänge bei mechanischer Geometrie.
- [Blender Manual — Weighted Normal Modifier](https://docs.blender.org/manual/en/latest/modeling/modifiers/normals/weighted_normal.html) — Flächengewichtete Normalen für scharfe, verzugfreie Panzerflächen ohne unnötige Stützschleifen.
- [Polycount Wiki — Normal Map Modeling](https://wiki.polycount.com/wiki/Normal_Map_Modeling) — Abgeschrägte Fugenwände (keine reinen 90°-Stufen) und zwingende UV-Schnitte entlang harter Kanten.
- [Polycount Wiki — Texture Baking](https://wiki.polycount.com/wiki/Texture_Baking) — Cage-Einsatz und getrennte Projektion enger Baugruppen gegen Übersprechen.
- [Epic Games — Physically Based Materials in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/physically-based-materials-in-unreal-engine) — Strikte Trennung von Dielektrika (Lack, Keramik, Gummi) und Metallen (Stahl, Messing), realistische Rauheitswerte ohne künstlichen Glanz.
- [Epic Games — Adding Detail Textures to Unreal Engine Materials](https://dev.epicgames.com/documentation/en-us/unreal-engine/adding-detail-textures-to-unreal-engine-materials) — Kachelnde 512er Mikro-Detailkarten für 50-cm-Nahsicht bei kleinem Speicherbudget.

## Phase 2 · D12 Watchbill Musterstück (2. Januar 2027)

- **Google Gemini Neon (High)** über Antigravity in T3 Code für die parametrische Hochmodell- und Spielnetz-Erstellung (`art-source/drones_v2/watchbill_geo.py`), das isolierte Hoch-auf-Spiel-Backen + Rigging/Export/Passungstest (`watchbill_bake_and_export.py`), die physisch geschichtete PBR-Kartensynthese (`watchbill_pbr.py`), das HDRI-/Grau-/Draht-Prüfskript (`watchbill_render.py`) sowie Sichtprüfung und Übergabebericht.
- **Lokale Werkzeuge:** Blender 5.3.1 (BMesh, Cycles CPU-Backen & HDRI-Rendering, Workbench Grau/Draht, FBX-Export/Rückimport), Python 3, NumPy, Pillow 13, Git, Git LFS, Gitleaks.
- **Projektinterne Prüfreferenz (lokal für Passungstest & HDRI-Montage, nicht im Drohnenordner dupliziert):** Unveränderte Spielwaffe `Patience` bei Commit `ce823c74` (`Patience.json`, `SK_Patience_LOD1.fbx`, `AS_Patience_Fire.fbx`, `AS_Patience_Reload.fbx`) sowie unveränderte Skelett-/Bewegungsverträge aus `jam/drohnen`. Bestehende Dateien unter `art-source/export/drones/` blieben unverändert.
- **Verwendete CC0-Scans & HDRI (Poly Haven, Lizenz: CC0 1.0 Public Domain):**
  1. [Derelict Airfield 02 (2K HDRI)](https://polyhaven.com/a/derelict_airfield_02) — CC0 · Realistische Tageslicht-Umgebungsbeleuchtung für die HDRI-Prüfbilder (nur lokal für Rendering, nicht im Spiel-Export).
  2. [Plaster Grey 04](https://polyhaven.com/a/plaster_grey_04) — CC0 · Grundlage für die kachelnde 512er Keramik-/CARC-Lack-Detailkarte (`T_DroneDetail_Ceramic_N/R.png`) und den Rollfeld-Boden im Prüfrender.
  3. [Rusty Metal Sheet](https://polyhaven.com/a/rusty_metal_sheet) — CC0 · Grundlage für die kachelnde 512er Walzstahl-Detailkarte (`T_DroneDetail_Steel_N/R.png`) und Stahl-Rauheitsvariation.
  4. [Green Metal Rust](https://polyhaven.com/a/green_metal_rust) — CC0 · Grundlage für die kachelnde 512er Abnutzungs-/Hitzemetall-Detailkarte (`T_DroneDetail_WearRust_N/R.png`) und organische Lackabplatzer-Masken.
- **Eigener gemeinsamer Flotten-Decal-/Trim-Atlas (Phase 2 Oberflächenrunde · 2. Januar 2027):** Prozedural über [drone_decals.py](../../art-source/drones_v2/drone_decals.py) (Python 3, NumPy, Pillow 13, Systemschrift DejaVu Sans Mono — Bitstream Vera / DejaVu-Lizenz) erzeugte `1024 × 1024`-Texturkarten unter `art-source/export/drones_v2/shared_decals/` (`T_DroneDecal_{BaseColor,Normal,ORM}.png`, DirectX `-Y`) mit 100 % eigenen geometrischen Schablonen, Blechstößen, Schraubenreihen, Wartungs-/Lüftungsklappen und Warnzeichen (keinerlei fremde Logos oder Marken).
- **Keine Bildgenerierung, keine fremden 3D-Modelle, keine Live-KI-Tests.** Alle Hochmodell-`.blend`-Dateien, Roh-Bakes (`.npy`), 1K/2K-CC0-Originale und verlustfreien PNG-Prüfbilder bleiben lokal außerhalb des öffentlichen Repos gesichert.
