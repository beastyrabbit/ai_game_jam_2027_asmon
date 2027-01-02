# Backen und Rückimport

1. Hochmodell und Nahstufe bei gleicher Pose im Graubild ohne Normalenkarte drehen. Silhouette, tiefe Risse und Untergriffe müssen in der Nahstufe bestehen bleiben. Eng benachbarte Teile wie Finger oder Platten getrennt projizieren, wenn fremde Konturen im Ergebnis auftauchen.
2. Feine Formen aus dem Hochmodell backen. Echte Messung und Näherung im Materialbericht trennen. Bei Ovid wurde die Hautdicke abgetastet, die Stoffdicke vorgegeben. Die Werkstattprobe schätzt die Dicke aus dem Höhenfeld.
3. FBX in eine leere Szene laden. Pro Stufe Materialnamen, Reihenfolge, UV-Fläche, Verzerrung, unbeabsichtigte Überlappungen und Bildzuordnung mit der Quelle vergleichen. Grundfarbe in sRGB, Datenkarten linear. Für jede Normalenkarte die Richtung aus der zugehörigen JSON lesen.

| Geprüfter Versuch | Grün für Unreal mit DirectX | Belegung |
| --- | --- | --- |
| [Ovid](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/3595bb76c7195b8fcb23520caa8a489fafe1d239/_bmad-output/modelle/ovid-standtest.md) | +Y einmal umkehren | ORM für Abschattung, Rauheit, Metall. CT für Krümmung und Dicke |
| [Läufer 03](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/af7f68960203dbfb1af2f9beb5412c1926cb4251/_bmad-output/gegner-3d/laeufer-ue.md) | +Y einmal umkehren, auch im Detail | ARCT für Abschattung, Rauheit, Krümmung, Dicke |
| [Werkstatt](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/7f156abd8a8c8d9658228e867052b2adc34be4e1/_bmad-output/welt-modelle/werkstatt.md) | Bereits DirectX | ACTR für Abschattung, Krümmung, Dicke, Rauheit |
| [Läuferkopf 06f](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/9f613d7c/_bmad-output/gegner-3d/laeufer-06f.md) (**Maßstab**) | Bereits DirectX `-Y` | ARCT (AO/Rauheit/Krümmung/Dicke) + 2 gemeinsame 512er Detail-Höhenkarten (`Mineral`, `Hide`) |

Zur Kontrolle Streiflicht von zwei Seiten über eine bekannte Erhebung führen. Bei vertauschten Kanälen kann eine Vertiefung glänzen oder eine Naht nach innen kippen.

## Maßstab-Verfahren ab Läuferkopf 06f (`9f613d7c`) · Übernahme für Ovid, Spucker & Spare 01

Abgenommen von Main als verbindlicher Weg von einem mehr-Millionen-Hochmodell (`11,43 Mio.` Tris) auf ein leichtes Spielnetz (`79.916` Tris) ohne sichtbaren Qualitätsverlust aus 50 cm und 2 m:

1. **Geometrie & Kontakte vor dem Backen:** Hochmodell und Spielnetz-Gitter (`LOD0`–`LOD2`) in Endauflösung auf **0 Eigen- und Fremdkontakte** sowie sauberen Schließ-/Bewegungsweg prüfen, bevor UVs und Backen starten. Nur echte, in 3D modellierte Formen (Poren, Stufen, Fugen, Falten) backen – keine aufgemalten Linien.
2. **UV-Entfaltung (SLIM / `MINIMUM_STRETCH`):** Nähte weg von harten Sichtkanten/Fasen legen, `>= 60 %` Atlas-Belegung anstreben (`06f`: `63,83 %`), hart prüfen: **0 Überlappungen**, **0 flache/umgedrehte UVs**, Flächen-Stretch `p50 ≈ 1,05`, `p95 < 1,4`.
3. **2K-Backen (DirectX `-Y`) & gemeinsame 512er Detailkarten:**
   - **Farbkarte (`Color`, sRGB):** reines Albedo (`COLOR`-Pass, **kein** Licht/Schatten eingebacken) mit `>= 6 px` Randdilatation.
   - **Normalenkarte (`Normal`, linear):** direkt in **DirectX `-Y`** für Unreal backen (in `materials.json` festhalten: Grün beim Import **nicht** umkehren; für Blender-Gegenrenders einmalig `1 - G` spiegeln und Seitenlicht-Schattenrichtung 1:1 mit dem Hochmodell abgleichen).
   - **Datenkarte (`ARCT`/`ORM`, linear):** AO, Rauheit, Krümmung/Metall, Dicke sauber getrennt; **Kopf/Fokus 2048 px, Körper/Panzer 1024 px** (Fall 3) kombiniert mit **gemeinsamen kachelnden 512er Detailkarten** je Werkstoffgruppe (z. B. `Mineral`/`Hide` oder Haut/Stoff/Metall).
4. **Harter FBX-Rückimport & Formverlust-Messung (`check.json`):**
   - Alle exportierten LOD-FBX in einer **leeren** Szene neu einlesen und automatisch prüfen: `0` fehlende Materialplätze, `0` Kontakte, `0` flache UVs, `0` unerwartet offene/gedrehte/Non-Manifold-Kanten, `0,0` Positions-/UV-Fehler, Tangentenfehler `< 1e-4`, unveränderte Knochennamen/Pivots.
   - **Formverlust je Körperteil messen** (Abstand Hochmodell → LOD0 in mm als `p50 / p95 / max`), damit tiefe Kerben und Bruchkanten nicht weggeglättet werden.
5. **Pflicht-Vergleichstafeln:** Hochmodell (links) direkt neben der **rückimportierten Spielfassung** (rechts) bei identischer Kamera, identischem Seitenlicht und identischen Detailkarten aus **50 cm** und **2 m** – jeweils in **Farbe/Seitenlicht** und **reinem Grau ohne Karten** (plus Drahtnetz). Erst wenn Hochmodell und Spielfassung im Seitenlicht aus 50 cm und 2 m kaum unterscheidbar sind, ist der Bake abnahmefähig.
6. **Verbindlicher 50-cm-Sichtmaßstab (`RunnerHead06f`-Gegenprobe, Vorgabe Main):** Neben **jedes** 50-cm-Prüfbild (Hochmodell wie Spielfassung — Figuren, Gegner, Waffen, Rüstungen, Drohnen, Weltteile) gedanklich oder direkt denselben 50-cm-Ausschnitt von **Läuferkopf `06f` (`9f613d7c`)** legen und fragen: **„Könnte beides aus demselben Spiel stammen?“** Wirkt eine Fläche im Vergleich wie zerknülltes Papier, blumenkohlartiges Einheitsrauschen, glatter sauberer Kunststoff, geschmolzener Käse oder ein leeres Mid-Poly-Blockout, geht das Modell **vor** Vorlage bei Main zurück! Erst echte geformte Schichten, ruhige Flächen neben scharfen Rissen/Abplatzern, klare Werkstofftrennung und saubere Kanten bestehen die Prüfung.
