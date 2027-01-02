# Drohnen-Muster · Übergabe Phase 1 (2. Januar 2027)

**Status:** Phase 1 abgeschlossen (Fotostudie, Aufbau-/Variations-/10-MB-Materialplan und leichte Realismus-Blockmodelle für die 6 bestätigten Drohnen). **Noch kein Hochmodell, kein 4K-Backen und kein FBX-Export.** Warte auf Prüfung und Urteil der **Jam: 3D-Leitung**.

## 1. Umfang und Bestandsschutz

- **Enthalten (strikter Umfang — nur die 6 vom User bestätigten Drohnen aus Auswahl 1 + „ja“ zur propellerlosen Antriebsrichtung):**
  - `01` **D01 Mote** · `02` **D02 Telltale** · `04` **D07 Sextant** · `06` **D12 Watchbill** (ausgearbeitetes erstes Musterstück) · `09` **D15 Towline** · `10` **D10 Skim**.
- **Ausdrücklich gesperrt und NICHT modelliert:** `D03 Lamplighter`, `D14 Gleaner`, `D09 Longhand`, `D23 Loom`, `D24 Warden`, `D30 Night Ferry`.
- **Unverändert:** Sämtliche bestehenden Exporte unter `art-source/export/drones/` wurden nicht berührt.

## 2. Lieferumfang auf `jam/3d-drohnen-muster`

- **Vorbereitung, Aufbau-, Anschluss-, Variations- & 10-MB-Materialplan:** [vorbereitung.md](vorbereitung.md) — enthält die exakte Übernahme aller Anschlüsse, Tauschplätze aus `baukasten.md` und aller Drehpunkte (`hinges_cm`) für **D01 Mote** (6 Knochen) und **D12 Watchbill** (28 Knochen inkl. Patience-Waffenschuh mit `11,86 cm` Bodenfreiheit und Schwebeflug-Nachladeregel) für die Abstimmung mit dem Code-Thread sowie aller 4 weiteren bestätigten Drohnen.
- **KI-, Foto- und Quellendokumentation:** [ki-und-assets.md](ki-und-assets.md) — dokumentiert Google Gemini Neon (High), lokale Werkzeuge, **29 verifizierte Wikimedia-Commons-Echtfotos** (nur angesehen, nicht gespeichert/hochgeladen/nachgezeichnet) aus allen 7 Themenfeldern und **6 konsultierte Fachanleitungen** (Blender Manual Bevel/Weighted Normal, Polycount Normal Map Modeling/Texture Baking, Epic UE PBR/Detail Textures).
- **Blockmodell-Skript:** [blockmodelle.py](../../art-source/drones_v2/blockmodelle.py) — erzeugt alle 6 Realismus-Blockmodelle im einheitlichen Maßstab (Ursprung am Boden `Z = 0`, `+X` vorwärts, `+Z` aufwärts) und rendert schnelle Workbench-Grau-/Drahtvorschauen über die gemeinsame Render-Sperre (`~5,1 s` Gesamtlaufzeit für alle 11 Vollauflösungsbilder).
- **Lokale Sicherung (außerhalb des öffentlichen Repos):** Die unveränderte `.blend`-Datei der 6 Blockmodelle, `metrics.json` und alle 11 verlustfreien PNG-Originale liegen lokal im Benutzer-Datenordner gesichert.

## 3. Gemessene Maße und Prüfbilder (volle Auflösung, reines Mattgrau ohne Normalenkarte)

| Drohne | Zielmaß L × B × H (cm) | Blockmodell gemessen (cm) | `Z_min` (cm) | Dreiecke | Prüfbilder |
|---|---:|---:|---:|---:|---|
| **D01 Mote** | 17,4 × 24,1 × 16,4 | 17,6 × 23,8 × 16,4 | 0,00 | 6.632 | [mote-schraeg.webp](bilder/mote-schraeg.webp) (1440×1080) |
| **D02 Telltale** | 75,5 × 63,9 × 24,0 | 75,5 × 64,3 × 24,0 | 0,00 | 6.420 | [telltale-schraeg.webp](bilder/telltale-schraeg.webp) (1440×1080) |
| **D07 Sextant** | 115,5 × 128,9 × 81,8 | 114,8 × 129,0 × 82,3 | 0,00 | 14.240 | [sextant-schraeg.webp](bilder/sextant-schraeg.webp) (1440×1080) |
| **D12 Watchbill** | 151,5 × 186,0 × 113,4 | 148,7 × 189,7 × 113,4 | 0,00 | 40.572 | [watchbill-gesamt.webp](bilder/watchbill-gesamt.webp) · [watchbill-seite.webp](bilder/watchbill-seite.webp) · [watchbill-detail-50cm.webp](bilder/watchbill-detail-50cm.webp) · [watchbill-waffenschuh-50cm.webp](bilder/watchbill-waffenschuh-50cm.webp) · [watchbill-draht.webp](bilder/watchbill-draht.webp) (alle 1920×1200) |
| **D15 Towline** | 314,0 × 343,0 × 265,2 | 308,9 × 341,5 × 265,2 | 0,00 | 17.612 | [towline-schraeg.webp](bilder/towline-schraeg.webp) (1440×1080) |
| **D10 Skim** | 299,6 × 381,7 × 99,0 | 300,5 × 383,4 × 99,0 | 0,00 | 4.476 | [skim-schraeg.webp](bilder/skim-schraeg.webp) (1440×1080) |
| **Alle 6 im Maßstab** | inkl. 190-cm-Spare-Referenzstab | gemeinsamer Boden `Z = 0` | 0,00 | — | [flotte-massstab.webp](bilder/flotte-massstab.webp) (1920×1080) |

*Maßhinweis Watchbill:* Der Patience-Platzhalter liegt am unveränderten Anschluss `payload (1, 0, 44)` (Platte `16 × 10 × 4,1 cm` bei `(1, 0, 47,69)`, ohne rückwärtigen Abschluss), mit exakter Ruhe-Bodenfreiheit `11,86 cm` unter dem Munitionskasten.

## 4. Vergleich Vorlagen vs. Blockmodell je Baugruppe und Werkstoff

| Baugruppe / Werkstoff | Was die 29 Echtfotos zeigen | Was unser Blockmodell zeigt (Phase 1) | Was für Phase 2 noch fehlt |
|---|---|---|---|
| **Gehäuseschalen & CARC-Beige** | Mehrschalige Platten mit `4–12 mm` Wandstärke, echten `2–5 mm` Fugen, Senkschrauben, kreidig-mattes Beige mit Kantenabrieb auf Grundierung/Stahl | Getrennte Hauben, Wartungsluken, Bolzenreihen, Rückenkiemen und sichtbarer Innenkiel (im Graubild ohne Normalenkarte klar lesbar) | Hochmodell-Mikrofasen, CC0-Keramik-/Lackkorn-Detailkarte, gebackene AO/Krümmung, gezielte Kantenabplatzer und rote Lackstreifen |
| **Vektordüsen, Klappen & Hitzemetall** | Mehrlagige Schubklappen mit Hitzeschild, innenliegender Kehle, offenen Aktuator-Gabelköpfen, Titan-Anlauffarben, Ruß und Öl an Lagern | 8 gestaffelte Düsengondeln mit getrennter Oberhaube, hohler Düsenkehle, Leitrippen, Lagerbacken, Schubstangen und doppelwandigen Klappen | Echt vertiefte statt aufgesetzte Kühlkiemen, versenkte Aktuator-Lagerbuchsen, Hitzeanlauffarben/Ruß-Verlauf und Öl-Rauheitskontrast |
| **Optik & 2 Bernsteinlichter** | Tief versenkte FLIR-Linsen hinter Blendschutz-Haube, mehrfach gestufte geschraubte Fassung, dunkles entspiegeltes Glas | Überhängender Blendschutz, gestufte Hauptoptik + FLIR-Fenster, verschraubter Rahmen, exakt 2 geschützte Bernstein-Wangenfassungen je Drohne | Schärfer gefaster Linsenring ohne Facettenwellen, getrennte Glas-/Antireflex-Materialien, Tag-/Nacht-Sichtprobe neben Gegnern |
| **Oleo-Beine, Kufen & Waffenschuh** | Oleo-Außenrohr + blanke Kolbenstange, Knicklenker, Hydraulik-Einziehzylinder, profilierte Kufen; Drehkranz mit Bolzen | 4 Oleo-Beine mit Einziehzylinder, Manschette, Knicklenker und Kufenschuh; verschraubter `swivel`-Kranz, U-Joch, exakte `Patience`-Platte (`11,86 cm` frei) | Ausmodellierte Fahrwerksbuchten am Rumpfbauch, kontinuierlich gebogener Panzerschlauch, echte Materialtrennung (Chrom/Guss/Gummi), Passprobe gegen hochaufgelöste Patience |
| **Winde, Seile, Käfige & Segel** | Gerillte Windentrommeln mit Fairlead, geschmiedete Schäkel an Eckösen, verschraubte Flansche | Grob gerillte Winde, 4 gespannte Seile zu Container-Eckklötzen (Towline); 6 offene Walzenkäfige + Astrolabium (Sextant); 3 geschwungene Segellamellen je Spitze (Skim) | Geschmiedete Schäkel/Seilführungen, Dampfkrümmer (Towline), gefrästes Astrolabium-Kreuzlager (Sextant), dichtere aerodynamische Lamellen + Kufenfederung (Skim) |

## 5. Selbst erkannte konkrete Schwächen der Blockmodelle (5 Punkte)

1. **Watchbill — Aufgesetzte statt vertiefte Düsen-Kühlkiemen & Aktuator-Durchdringung (`watchbill-detail-50cm.webp`):** Die drei seitlichen Kühlkiemen an den Vektordüsen sitzen noch als aufgesetzte Rechteckblöcke statt als echt nach innen eingeschnittene Lamellen-Schächte; zudem tauchen die oberen Enden der Schubklappen-Aktuatoren ohne eigene Lagerbuchsen direkt in die Seitenwand der Düsengondel ein.
2. **Watchbill — Facetten am Linsenring & geknickter Versorgungsschlauch (`watchbill-detail-50cm.webp`, `watchbill-waffenschuh-50cm.webp`):** Die vordere Kante des runden Hauptoptik-Rings zeigt mangels Kantenfase noch leichte Polygon-Wellen; der Kabelstrang hinter dem U-Joch besteht noch aus zwei hart abgewinkelten Zylindern statt aus einem kontinuierlich gekrümmten Panzerschlauch mit Tüllen.
3. **Watchbill — Fehlende Fahrwerksbuchten & offene Kinematikprüfung gegen neue Patience (`watchbill-seite.webp`):** Am Rumpfbauch fehlen noch die vertieften Aufnahmebuchten für die 4 einziehbaren Oleo-Beine; die Kollisions-/Freigangprüfung der neuen Geometrie über alle 5 Clips (`Takeoff`/`Land`/`Brake`) und gegen die hochaufgelöste Patience aus `jam/3d-patience` steht noch aus.
4. **Towline, Sextant & Skim — Grobheit an Sekundärverbindungen (`towline-schraeg.webp`, `sextant-schraeg.webp`, `skim-schraeg.webp`):** Bei Towline enden die Lastseile an schlichten Eckblöcken statt an geschmiedeten Wirbelschäkeln/Ösen; bei Sextant durchdringen sich die Astrolabium-Bögen im Scheitel ohne gefrästes Kreuzlager; bei Skim sind Flügel-Rumpf-Übergang und Feldsegel-Kanten mit 4.476 Dreiecken noch sichtbar eckig und ohne ausgeformte Kufenfederung.
5. **Mote & Telltale — Kleinteil-Shading & fehlende Kabel/Bügel (`mote-schraeg.webp`, `telltale-schraeg.webp`):** Motes Zyklopen-Visierring zeigt am Rand dieselbe leichte Rohrkanten-Welligkeit wie Watchbills Linse, und der Hängelampe fehlt noch der Schutzbügel; Telltales Fühlergabel braucht noch seitliche Messkabel und Gelenkschrauben. *(Alle 6 Modelle sind planmäßig noch ohne UVs, Hochmodell-Backen, Werkstoffe und Skelett-Export.)*

## 6. Nächster Schritt (wartet auf Urteil der 3D-Leitung)

Nach Prüfung und Freigabe dieser Phase-1-Vorbereitung durch **Jam: 3D-Leitung** (und ggf. Nachbesserung der Blockform an Watchbill):
1. **Hochmodell von D12 Watchbill** als erstem einzelnem Musterstück (Behebung der Punkte 1–3, echte Vertiefungen, Verschraubungen, Fahrwerksbuchten, Kabeltüllen), noch **keine Serie** für die anderen 5 vor User-Freigabe.
2. Ableitung des Spielnetzes (inkl. sauberer UV-Schnitte an harten Kanten, geteilter Düsen-UVs für das 10-MB-Ziel), Backen von Normalen/AO/Krümmung/Dicke, Aufbau der getrennten PBR-Werkstoffe mit kachelnden 512er Detailkarten (CC0-Scans) und realistische HDRI-Prüfbilder (Gesamt, 2 m, 50 cm, Grau, Draht) sowie Rückimport- und Patience-Passungstest.
