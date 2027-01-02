# Drohnen-Muster · Übergabe Phase 2: Musterstück D12 Watchbill (2. Januar 2027)

**Status:** Phase 2 für das **einzelne Musterstück `D12 Watchbill`** abgeschlossen (Hochmodell -> isoliertes Backen -> getrennte PBR-Werkstoffe mit CC0-Detailkarten -> 28-Knochen-Rig + 5 Clips -> modularer FBX-Export -> Rückimport- & Patience-BVH-Passungstest -> volle HDRI-, Grau- und Draht-Prüfbilder). **Keine Serie** für Mote, Telltale, Sextant, Towline oder Skim begonnen; zweite Gruppe (inkl. `D14 Gleaner`) bleibt gesperrt; `art-source/export/drones/` unverändert. Warte auf Sichtprüfung und Urteil der **Jam: 3D-Leitung**.

## 1. Umsetzung aller Auflagen aus Phase 1 (3D-Leitung + Main)

| Auflage | Konkrete Umsetzung am Musterstück `D12 Watchbill` | Sichtbar in |
|---|---|---|
| **3D-Leitung 1: Düsen-Kühlkiemen, Aktuator-Lager & Versorgungsschlauch** | Alle 8 Vektordüsen tragen echt vertiefte Kühlkiemen-Buchten (gerahmter Schacht + 5 schräge Lamellen + Messing-Rahmenschrauben). Alle Schubklappen-Aktuatoren hängen über gefräste Gabelkopf-Lagerbuchsen an Gondel und Klappe. Der geknickte V-Rohr-Schlauch hinter dem U-Joch ist durch einen weich geführten, 28-segmentigen gerippten Panzerschlauch (Bezier) mit Messing-Tüllen und Schellen ersetzt (`Z >= 49,3 cm`). | [wb-hdri-50cm-optik-duese.webp](bilder/watchbill_v2/wb-hdri-50cm-optik-duese.webp) · [wb-hdri-50cm-waffenschuh.webp](bilder/watchbill_v2/wb-hdri-50cm-waffenschuh.webp) |
| **3D-Leitung 2 + Main 3: Tiefe Front-Optik mit Glas, Schutzblende & Kabelführung** | Flacher Frontkasten durch eine `8,5 cm` tiefe gepanzerte Optik-Kammer mit überhängendem Blendschutz, Unterlippe und Seitenwangen ersetzt. Darin sitzt tief versenkt eine 64-Segment-Drehteil-Optikfassung (ohne Facettenwellen) mit 8 Sockelschrauben, Blendenringen und dunklem konvexem AR-Optikglas, FLIR-Fenster mit Schutzstäben, zwei sauber verlegten Panzersensor-Kabeln mit Messing-Tüllen sowie exakt **zwei ruhigen Bernsteinlichtern** in geschützten Wangenfassungen. | [wb-hdri-50cm-optik-duese.webp](bilder/watchbill_v2/wb-hdri-50cm-optik-duese.webp) · [wb-grau-ohne-normal.webp](bilder/watchbill_v2/wb-grau-ohne-normal.webp) |
| **3D-Leitung 3 + Main 1: Mechanischer Träger, Fahrwerksbuchten, kräftige Beine & Flugstellung** | Sichtbarer geschmiedeter Querträger mit Knotenblechen und Messing-Verschraubung am Rumpfbauch, dazu 4 tiefe nach hinten offene Fahrwerksbuchten (`32 cm` lang) mit Innenrippen und Gabelkopf-Drehlagern. Alle 4 Oleo-Beine erhielten umschließende Keramik-Schienbeinpanzer, diagonale Zugstreben, geklemmte Hydraulikleitungen, massive geschmiedete H-Profil-Knicklenker und gummibereifte Kufen (`Z_min = 0,00 cm`). Die eingefahrene Schwebepose (`+1,35 rad`) ist im HDRI-Flugbild belegt. | [wb-hdri-seite-2m.webp](bilder/watchbill_v2/wb-hdri-seite-2m.webp) · [wb-hdri-schweben.webp](bilder/watchbill_v2/wb-hdri-schweben.webp) · [wb-hdri-50cm-waffenschuh.webp](bilder/watchbill_v2/wb-hdri-50cm-waffenschuh.webp) |
| **3D-Leitung 3: Waffenschuh-Joch & Rückstoßführung** | 12-fach verschraubter Azimut-Drehkranz (`swivel`), äußere Versteifungsrippen am U-Joch, gefräste Schwalbenschwanz-Rückstoßschienen und seitliche Rückstoßpuffer an der exakten `Patience`-Platte (`16 × 10 × 4,1 cm` bei `(1, 0, 47,69)`, ohne rückwärtigen Abschluss). | [wb-hdri-50cm-waffenschuh.webp](bilder/watchbill_v2/wb-hdri-50cm-waffenschuh.webp) |
| **Main 2: Abwechslung an den 8 Düsen ohne eigene Kartensätze** | Alle 8 Düsen teilen sich 1 `1024er` Drive-Atlas (`T_WB_Drive_*`). Drei Düsen tragen individuelle Feld-Nachrüstungen/Reparaturen (auf reservierter neutraler UV-Ecke ohne Zusatzkarte): `Drive_-1_1` geschraubte Stahl-Ersatzplatte, `Drive_1_0` Thermosensor-Sonde + Messing-Spannband, `Drive_-1_3` vorderer Steinschlag-Abweiser; dazu individueller Verschleiß je Düse über den `Wear`-Vertex-Farbkanal. | [wb-hdri-gesamt.webp](bilder/watchbill_v2/wb-hdri-gesamt.webp) · [wb-hdri-heck-2m.webp](bilder/watchbill_v2/wb-hdri-heck-2m.webp) |

## 2. Lieferumfang, Prüfbilder und Exporte (`jam/3d-drohnen-muster`)

- **Export-Ordner (neu, lässt `art-source/export/drones/` unberührt):** `art-source/export/drones_v2/Watchbill/`
  - Teileliste & Skelettvertrag: [Watchbill.json](../../art-source/export/drones_v2/Watchbill/Watchbill.json) (28 Knochen, exakt identische `hinges_cm` und 5 Clips `AS_WB_Hover/Bank/Brake/Takeoff/Land` bei 30 fps)
  - Unreal-Materialvertrag: [Watchbill_materials.json](../../art-source/export/drones_v2/Watchbill/Watchbill_materials.json) (alle 8 Werkstoffplätze getrennt, DirectX-`-Y`-Normalen, sRGB/Linear, Mess-/Backhinweise, Bindung der gemeinsamen 512er CC0-Detailkarten `../shared_details/`)
  - Rückimport-, UV- & Patience-Prüfbericht: [checks.json](../../art-source/export/drones_v2/Watchbill/checks.json)
  - Modulare FBX ohne eingebettete Bildpfade: `SK_WB_{Frame,Face,Antenna,Drive,Mount,Weapon}_LOD{0,1,2}.fbx` + `AS_WB_{Hover,Bank,Brake,Takeoff,Land}.fbx`
  - Gebackene Texturen: `textures/T_WB_Body_{BaseColor,Normal,ORM,CT}.png` (2048 px) und `textures/T_WB_Drive_{BaseColor,Normal,ORM,CT}.png` (1024 px, 8× geteilt) + gemeinsame 512er CC0-Detailkarten unter `art-source/export/drones_v2/shared_details/`
- **Skripte:** [watchbill_geo.py](../../art-source/drones_v2/watchbill_geo.py) · [watchbill_pbr.py](../../art-source/drones_v2/watchbill_pbr.py) · [watchbill_bake_and_export.py](../../art-source/drones_v2/watchbill_bake_and_export.py) · [watchbill_render.py](../../art-source/drones_v2/watchbill_render.py)
- **Prüfbilder in voller Auflösung (`1920 × 1200`, WebP aus den verlustfreien PNG-Originalen; Originale & Hochmodell-`.blend` lokal außerhalb des Repos gesichert):**
  - HDRI-Tageslicht Gesamt (mit unveränderter `Patience` bei `ce823c74`): [wb-hdri-gesamt.webp](bilder/watchbill_v2/wb-hdri-gesamt.webp)
  - HDRI 2 m Seite (alle 4 Kufen, Fahrwerksbuchten, `11,86 cm` Patience-Bodenfreiheit): [wb-hdri-seite-2m.webp](bilder/watchbill_v2/wb-hdri-seite-2m.webp)
  - HDRI 2 m Heck (Düsenkehlen, 12 Hitzeschilde, Klappen, Feldreparaturen, Flossen): [wb-hdri-heck-2m.webp](bilder/watchbill_v2/wb-hdri-heck-2m.webp)
  - HDRI 50 cm Optik + Frontdüse (tiefe Optik-Kammer, 64-Seg-Fassung, Kabeltülle, 5-Lamellen-Kühlbucht): [wb-hdri-50cm-optik-duese.webp](bilder/watchbill_v2/wb-hdri-50cm-optik-duese.webp)
  - HDRI 50 cm Waffenschuh + Fahrwerk (Drehkranz, geripptes U-Joch, Rückstoßschienen, Panzerschlauch, H-Knicklenker, Patience-Freigang): [wb-hdri-50cm-waffenschuh.webp](bilder/watchbill_v2/wb-hdri-50cm-waffenschuh.webp)
  - HDRI Schwebepose (eingefahrene Beine unter Buchten, geöffnete Schubklappen): [wb-hdri-schweben.webp](bilder/watchbill_v2/wb-hdri-schweben.webp)
  - Reines Mattgrau ohne Normalenkarte (Geometrieprüfung): [wb-grau-ohne-normal.webp](bilder/watchbill_v2/wb-grau-ohne-normal.webp)
  - LOD0-Gitternetz: [wb-draht.webp](bilder/watchbill_v2/wb-draht.webp)

## 3. Technische Messwerte, FBX-Rückimport, Patience-Passung & 10-MB-Rechnung

- **Geometrie:** Hochmodell `172.680` Dreiecke; Spielnetz `LOD0 = 113.484` (`Frame 33.860`, `Face 10.848`, `Antenna 1.592`, `Drive 60.156`, `Mount 6.760`, `Weapon-Fallback 268`), `LOD1 = 40.849`, `LOD2 = 13.174`.
- **FBX-Rückimport (`checks.json`, alle 18 Mesh-FBX in leerer Szene neu geladen):**
  - Knochenabweichung über alle 28 Gelenke: **`0,0000 cm`**
  - Flache/entartete UV-Dreiecke (`Stock`): **`0`** über sämtliche Stufen und Steckplätze
  - Gewichtsfehler (`bad_weight_verts`): **`0`**
  - Keine Bildpfade in den FBX eingebettet (`embed_textures=False`, Bild-Nodes beim Export getrennt)
- **Echter BVH-Passungstest gegen unveränderte `Patience` (`ce823c74`, `SK_Patience_LOD1` + `Fire` + `Reload`):**
  - `Rest` (1 Probe): `lowest_z_cm = 11,860`, Schwebefreigang `45,860 cm`
  - `Fire` (4 Proben): `lowest_z_cm = 11,860`, Schwebefreigang `45,860 cm`
  - `Reload` (88 Proben): `lowest_z_cm = -14,139` (bestätigt Nachladen nur schwebend!), Schwebefreigang `19,861 cm`
  - Oberflächen-Überschneidungen gegen gelandete und schwebend eingefahrene Watchbill-LOD0: **`0`**
- **Größenmessung & ehrlicher 10-MB-Befund:**
  - Rohdaten im Export: FBX `7,81 MB` · Watchbill-PNGs `15,97 MB` · geteilte 512er CC0-Detailkarten `0,99 MB` -> **`22,15 MB`** als rohes Deflate-ZIP.
  - **Geschätzte Unreal-Paketgröße (BC1/BC5 + Mips + Deflate):** **`~10,19 MB`** (Watchbill allein inkl. gemeinsamer 512er Detailkarten).
  - **Konsequenz fürs 10-MB-Flottenziel:** Mit `2048er` 4-Karten-Body (`BaseColor`, `Normal`, `ORM`, `CT`) + `113K` LOD0 füllt Watchbill allein das vorläufige 10-MB-Budget bereits aus. Nach der ersten realen Unreal-Packmessung lässt sich Watchbill ohne Qualitätsverlust in der 2-m-Ansicht sofort auf **`~3,4–4,5 MB` gepackt** bringen über drei saubere Hebel: (a) `CT`-Karte im Spielpaket streichen (Abnutzung liegt schon gebacken in `BaseColor`/`ORM`, spart `~1,7 MB`), (b) `LOD0` auf `~60K` straffen (spart `~1,1 MB`), (c) `Body` auf `1024 px` testen (die 512er CC0-Detailkarten halten die 50-cm-Struktur scharf, spart `~4,0 MB`).

## 4. Vergleich Vorlagen vs. Watchbill v2 je Baugruppe und Werkstoff

| Baugruppe / Werkstoff | Was die 29 Echtfotos zeigen | Was Watchbill v2 zeigt | Was noch fehlt / offen bleibt |
|---|---|---|---|
| **CARC-Beige & rote Streifen (`M_WB_CeramicBeige`)** | Mattes kreidiges Wüstenbeige (`R 0,68–0,85`), verwitterte Kennstreifen, punktuelle Kantenabplatzer über Grundierung bis Blankstahl | Mattes, harmonisch zu `Patience` abgestimmtes Militärbeige mit oxidierten roten Streifen, punktuellen Kantenabplatzern (Normalen-Gradient), CC0-Keramikkorn und Fugen-AO | Manuelle UV-Nähte weg von Sichtfasen gegen kleine Back-Sägezähne an der vorderen Haube; militärische Stencils/Wartungshinweise |
| **Struktur-Walzstahl (`M_WB_DarkSteel`)** | Dunkler gewalzter/gegossener Militärstahl ohne Riffelblech, abgeriebene Kanten, Schmutz in Buchten | Glatter CC0-Walzstahl (`rusty_metal_sheet`), tiefer Kontrast in Fahrwerksbuchten, U-Joch, Kühlkiemen-Buchten und Düsenkörpern | Fahrwerksbuchten hinten noch etwas kastenförmig statt strömungsgünstig in die Flügelwurzel eingestrakt |
| **Hitzemetall, Ruß & Öl (`M_WB_HeatMetal`)** | Titan-Anlauffarben (Stroh-Violett-Blau), matter Ruß in der Kehle, dunkle glänzende Ölfahnen an Lagern | 12 überlappende Düsenblätter, tiefe Kehle mit Leitrippen, in `T_WB_Drive_BaseColor` angelegte Anlauffarben und Ruß | Anlauffarben und dunkle Öl-Schlieren an den Klappenlagern im Tageslicht-HDRI noch zu zurückhaltend, stärker akzentuierbar |
| **Chromstahl & Messing (`M_WB_MachinedSteel`, `M_WB_Brass`)** | Blanke Oleo-Kolbenstangen, Schubstangen, Führungsbahnen; gealtertes Messing an Schrauben/Tüllen | Klare metallische Trennung an Oleo-Stangen, Aktuatorstangen, Rückstoßschienen, Sechskantschrauben, Buchsen und Schlauchtüllen | Schmierfilm-Übergang direkt an der Abstreifdichtung noch feiner ausarbeiten |
| **Optikglas, Gummi & 2 Bernsteinlichter** | Tief versenkte dunkle AR-Optik hinter Blendschutz, matte staubige Gummipads, ruhige Positionsleuchten | Tiefe Optik-Kammer mit 64-Seg-Fassung, dunklem Meniskusglas, FLIR-Schutzstäben, Kabeltüllen, matten Kufenpads, geripptem Gummischlauch und exakt 2 ruhigen Bernsteinlichtern | Sichtprüfung der zwei Bernsteinlichter bei Nacht/Gegenlicht im Unreal-Level noch offen |

## 5. Selbst erkannte konkrete Schwächen an Watchbill v2 (5 Punkte)

1. **Sichtbare Back-Sägezähne an einzelnen Sichtfasen (`wb-hdri-50cm-optik-duese.webp`):** Am vorderen Übergang der Keramik-Haube zum Blendschutz und oben rechts an der rechten Stirn-Düse erzeugt `Smart Project` UV-Schnitte direkt auf den Fasen, was bei 50 cm kleine helle Treppchen zeigt. In einer Nachbesserung gehören die Haupt-Karosserie-Inseln manuell ohne Fasen-Schnitt entfaltet.
2. **Schienbeinpanzer-Kante am Oleo-Zylinder (`wb-hdri-50cm-waffenschuh.webp` rechts, `wb-hdri-seite-2m.webp`):** Die abgeschrägte untere Kante der Keramik-Beinverkleidung schneidet sich mit leichter Zacken-Schattierung in den runden Oleo-Zylinder; dort braucht es einen sauber abgesetzten Kragen mit klarem Spiel.
3. **Zu dezente Hitzeanlauffarben & Ölspuren im HDRI (`wb-hdri-heck-2m.webp`, `wb-hdri-seite-2m.webp`):** Obwohl Titan-Violett/Blau in der Drive-Textur angelegt ist, wirken die 12 Düsenblätter und Klappenlager im hellen Außenlicht-HDRI noch relativ grau; gezielte dunkle Rußfahnen und glänzende Öl-Ausläufe an den Klappenlagern erhöhen den Helldivers-2-Realismus deutlich.
4. **Kastenförmige Rückseite der Fahrwerksbuchten & Kufen-Überstand im Schwebeflug (`wb-hdri-heck-2m.webp`, `wb-hdri-schweben.webp`):** Die Buchten tragen die Beine glaubwürdig, könnten aber nach hinten aerodynamischer in die Flügelwurzel übergehen. Beim Einfahren (`+1,35 rad`, unverändertes 28-Knochen-Skelett) ragen die Kufen unter den Buchten noch leicht hervor; ein zusätzliches teleskopisches Einfahren der Kolbenstangen würde einen neuen Unterknochen erfordern und wurde zugunsten der Code-Skelett-Kompatibilität bewusst nicht erzwungen.
5. **10-MB-Gesamtziel bei 2048er 4-Karten-Satz noch überschritten (`checks.json`):** Watchbill allein liegt geschätzt bei `~10,19 MB` Unreal-BC+Deflate (rohes ZIP `22,15 MB`). Nach der ersten Unreal-Packmessung sollten `CT`-Verzicht, `60K`-LOD0-Straffung und ein 1024-vs-2048-Bildvergleich (mit 512er CC0-Detailkarten) die Flotte sicher unter 10 MB drücken.

## 6. Nächster Schritt

Warte auf Sichtprüfung und Urteil der **Jam: 3D-Leitung** (und ggf. User-Vorlage) zu `D12 Watchbill`. Erst nach Rückmeldung entweder gezielte Polierrunde an den 5 genannten Punkten oder — nach User-Freigabe des Musterstücks — Übergang zur nächsten bestätigten Drohne. **Keine Serie vor User-Ja.**
