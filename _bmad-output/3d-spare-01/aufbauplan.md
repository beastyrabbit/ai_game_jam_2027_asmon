# Spare · Rüstung 01 Mittel · Aufbauplan und offene Ansichten

2. Januar 2027 · [Übergabe](uebergabe.md) · [KI und Quellen](ki-und-assets.md)

Dieser Aufbauplan leitet alle fehlenden Ansichten (Seite, Rücken, Draufsicht, Kragenunterseite, Plattenhalter, Gurtführung, Stiefelsohlen) für **A01 Mittel** (`Helmet`, `Chest`, `Legs`, `Boots`) aus den bestätigten Frontvorlagen ([trupp-06.png](../concept-art-figuren/trupp-06.png) ganz links, [vergleich-v3-1.webp](../concept-art-figuren/varianten/vergleich-v3-1.webp) Spalte 1 / Reihe 2) und der erweiterten Fotostudie (118 Echtfotos) ab. Zielmaßstab ist moderner Realismus auf Niveau **Helldivers 2** mit vollständig eigenen Formen.

## Verbindliche Abgrenzung (Phase 1)

- **Kein Gesicht, keine bloßen Hände, keine Haut:** Kommen laut Main-Bestätigung geschlossen aus Ovids Grundlage.
- **Handschuhe (`Gloves`) zurückgestellt:** Die endgültige Innenpassung, Fingergewichte und Griffpose warten auf Ovids Hand. Das Blockmodell umfasst daher gezielt die vier eigenständigen Slots **`Helmet`, `Chest`, `Legs` und `Boots`**.
- **Unveränderte Bestände:** `art-source/export/spare/`, `Shoulder_R` (`(16, 26, 166)` in Unreal), Skelett (70 Knochen), 20-Punkte-Nahtringe (`interfaces.json`) und Hüllgrenzen (`envelopes.json`) bleiben vollständig unangetastet.

## Grundprinzipien aus Fotostudie und Artikulations-Leitfaden

1. **Durchgehender dunkler Unteranzug als Träger:** Jede starre Verbundplatte sitzt über einem gesteppten/gerippten ballistischen Unteranzug aus mattem Gewebe und Leder/Cordura. Keine Platte schwebt frei; jede trägt sichtbare Halter, Gurtösen, Nieten oder Klemmschnallen (Fotos 89–103).
2. **Kein Überbrücken von Biegegelenken:** Starre Schalen enden vor Hals-, Schulter-, Ellenbogen-, Knie- und Knöchelgelenk. Bewegliche Zonen (Achselkeil, Ellenbogenbeuge, Kniekehle, Spannfalte) bleiben weiches, faltenfähiges Material (Fotos 25–28, 95–100).
3. **Materialtrennung (Vorbereitung für späteres Hochmodell/Materialsetup):**
   - **Cremeweißer Keramik-/Kompositpanzer** (matt-seidenmatt, gefaste Kanten, sichtbare Wandstärke 8–12 mm, später Kantenabplatzer auf dunkles Trägermaterial).
   - **Oxidrote Akzent- und Unterplatten** (abgesetzte Lage unter Brustkeil, Schulterkappe, Oberschenkel- und Schienbeinflanke, nicht bloß aufgemalter Streifen).
   - **Dunkler ballistischer Unteranzug & Cordura-Gurte** (tiefmattes Ripstop/Webbing, Stepprippen an Gelenken).
   - **Dunkles Metall / Beschläge** (Gurtklammern, Nieten, Visierscharniere, Rückenstrebe).
   - **Getöntes Polycarbonat-Visier** (eigene gekrümmte Scheibe hinter umlaufender Gummidichtung).

---

## Ableitung je Baugruppe und fehlender Ansicht

### 1. Helm (`Helmet` · `head`, `neck_02`)

- **Front & Seite (streng nach `trupp-06.png` ganz links + Fotos 29–48):**
  - Großer, runder Dom **OHNE Klonkrieger-Mittelkamm** (24-Segment-Schädelkuppel bis Z 192,0 cm, steiler Hinterkopf) mit **deutlich nach vorn überstehender, dicker Stirnkante / Visierbraue** (X bis 20,7 cm).
  - **Schmaleres, tief eingelassenes, gekrümmtes Visier** (Z 173,4–179,0 cm, 5,6 cm hoch) im Schatten des Stirnschirms, getrennt durch eine umlaufende dunkle Gummidichtung.
  - Nach vorn gezogener, hoher, kantig-trapezförmiger Kinnschutz (Z 164,3–173,4 cm) mit zurückgesetztem Atemgitter.
  - **Seitlich tief sitzende Kapseln** auf Kieferhöhe (Z 165,4–172,0 cm): große markante Kapsel links (`|Y| = 15,73 cm`, 2,36 cm seitliche Reserve zur Schulter), während die **untere rechte Wangen-/Kinnpartie (Schaftseite)** nach `7a702c77` bewusst um 3,05 cm schlanker bleibt (`|Y| = 12,68 cm`), damit die Wange im Anschlag sauber anliegt, ohne in den Hinterschaft zu schneiden.
- **Rücken & Unterseite:**
  - Der Hinterhelm schließt oberhalb **Z 164,3 cm** mit bogenförmigem Nacken-Freigang ab (`head Y −20°` in Hocke, `±35°` Kopfdrehen).
  - Darunter schließt ein weicher, dunkler Halseinsatz (`neck_02`, Radius ≤ 7,8 cm) bündig an den 20-Punkte-Halsring (`(0, 0, 165)`, Radius 7,2 cm, Tiefe +4 cm) an.
- **Draufsicht:**
  - Großer runder Dom ohne Kamm, ausgeprägte Stirn-Überhangkante, links große tiefe Seitenkapsel, rechts schlanke Anschlagwange.

### 2. Brust, Kragen, Schultern und Rücken (`Chest` · `pelvis`, `spine_01..05`, `neck_01`, `neck_02`, `clavicle`, `upperarm`, `lowerarm`)

- **Schutzkragen inkl. Unterseite & symmetrische Schultertasche (Fotos 9–12, 101–106; Vorgabe `7a702c77` auf `jam/3d-sturmgewehr`, Variante B `12 / 6 / 162` cm UE):**
  - **Zwei durchgehende, schräge, helle Kragenplatten:** Rahmen den Hals innen bis `Z = 159,4 cm` (`|Y| ≤ 5,6 cm`) und ziehen als zusammenhängende dick gefaste Platten unterhalb `Z = 155,5 cm` nach außen zur Schulter (keine losen Kacheln, keine schwarzen Quader!).
  - **Rechte Schultertasche / Schaftauflage (`7a702c77` Variante B, offiziell beschlossen auf `(12 / 6 / 162)` cm UE):** Flacher, weich nach hinten-außen abfallender Schulter-Träger mit ebener Schaftauflage bei **`UE Y ∈ [6; 12] cm`**, **`Z ∈ [156; 166] cm`**, **`X = 12,54 cm`** (Normale ~2,3° zu `+X`, streng `≤ 10°`), **`0` Kragen-Hindernissen** und Schulterpolster (`clavicle`) erst ab `|Y| ≥ 18,09 cm > 14 cm`. **Kein hochstehender Schulter-Aufsatz/Kasten**: Die Schulterplatten bleiben tief (`Z ≤ 161,26 cm`) mit `2,36 cm` seitlicher Profilreserve zum Helm. `Chest.core` in `envelopes.json` deckelt feste Geometrie bei `Z = 163 cm`; `Z = 163–166 cm` bleibt komplett leer ohne Stufe.
- **Front (streng nach `trupp-06.png` ganz links – KEIN Fass-Bauch!):**
  - **Wuchtiger, dicker V-Brustpanzer:** Zwei 3,2 cm dicke, breit gefaste cremeweiße Haupt-Brustkeile (Z 129–153) über einer weit vorstehenden, dicken **oxidroten V-Unterplatte** bis Z 123,8 (`Mount_Tags` bei X 21,6 / Y 0 / Z 151, `Mount_Badge` bei X 20,6 / Y +10 / Z 145 in Blender).
  - **Schlanker dunkler Bauch statt Fass-Platten:** Unter dem V-Brustpanzer zeigt sich der athletisch taillierte, quer-gerippte dunkle Unteranzug mit höchstens einer schmalen, dunklen beweglichen Rippen-Spange direkt unter dem V und seitlichen Gurten bis zur dichten Gürteltaschenreihe.
- **Seitenansicht, Schultern & Achselraum (Fotos 25–28, 89–94):**
  - Breite, dick gefaste 2-lagige Schulterplatten (cremeweiß über ausladender **oxidroter Unterplatte**, `|Y|` bis `40,5 cm`, `Z ≤ 161,26 cm`), darunter dicke Oberarm-Panzerplatten und offener Achsel-Bewegungsraum bis zu den 20-Punkte-Ellenbogenringen (`(−2, ±40, 130)`, Radius 6,2 cm).
- **Rückenansicht & bündige `M_Health`-Rückeneinheit (Fotos 107–112):**
  - Zwei eng am Rückenprofil anliegende, doppelt gefaste cremeweiße Schulterblatt-Platten (mit oxidroter Oberkante, ohne Luftspalt zum Torso) rahmen einen schräg abgefasten, direkt aus dem Rücken wachsenden **Wirbelsäulen-Träger** ein.
  - An diesem Träger auf `spine_04` sitzt die Lebensanzeige **`M_Health`** exakt an **X = −25,58 cm, Z = 127…143 cm, halbe Breite bis 4,4 cm** (UV0.U = `(Z − 127) / 16`).
  - Darüber liegt flach ein kompakter Bergegriff; darunter schmiegt sich eine bündige trapezförmige Lendenpanzerung direkt an den unteren Rücken (Z 106,8–125,2, ohne Abstehen in der Seitenansicht).
- **Draufsicht:**
  - Klare V-förmige Schulterlinie; Kragen bildet ein geschlossenes, hinten abgesenktes Oval um die Halsöffnung; breite Schulterträger laufen sichtbar zwischen Kragen und Schulterkappen hindurch; Rückenanzeige liegt bündig in der hinteren Rumpfkontur (`X ≥ −27,5`, innerhalb `Chest.core X ≥ −28`).

### 3. Hüfte, Oberschenkel und Knie (`Legs` · `pelvis`, `thigh`, `calf`)

- **Anschlüsse:** Deckungsgleich am 20-Punkte-Taillenring (`(0, 0, 106)`, Radien 12 × 16 cm, Tiefe −6 cm) und an beiden 20-Punkte-Knieringen unter dem Knie (`(2,4, ±17,8, 50)`, Achse `(−3, ±4, −44)`, Radius 7,7 cm, Tiefe −8 cm).
- **Hüfte, Gürtel & volle Taschenreihe (aus `trupp-06.png` + Fotos 101, 111):**
  - Schwerer dunkler Einsatzgürtel mit zentraler Koppelschnalle und **voller, lückenloser Reihe kastenförmiger Gürteltaschen** rings um Front und Flanken (Respektierung von `Mount_Pouches` bei `(−17,5, 0, 105)` und `Mount_Holster` bei `(0, −27, 86)` in Blender).
  - Dicker, kantig gefaster Tiefschutzblock vorn, über Gurtlaschen eingehängt; hinten bündiger zweigeteilter Gesäß-/Lendenschutz.
- **Oberschenkel & Plattenhalter (Seite & Rücken):**
  - Oben-außen sitzt eine dicke, bündig auf dem Hüftpolster aufliegende Hüft-/Tasset-Platte (kein Schweben in der Seitenansicht!).
  - Darunter sitzen **mehrere getrennte dick gefaste Oberschenkelplatten nebeneinander mit klarer dunkler Fuge dazwischen**: vordere-äußere Hauptplatte + eigenständige vordere-innere Platte (beide mit dickem **oxidrotem Streifen unten**) + seitlich-hintere Flankenplatte für ein volles Beinprofil.
  - **Rückseite Oberschenkel:** Keine starren Hinterplatten; zwei Haltegurte mit 3-teiligen Klemmschnallen hinten fixieren die Platten.
- **Massiver, vorstehender Knieblock (Fotos 95–100, `trupp-06.png`):**
  - Dicker, weit nach vorn vorstehender, groß-facettierter 3D-Knieblock (Tiefe ~5,5 cm, bis `X = 18,8 cm`), tief und bündig im Knie-Trägerpolster verankert (0 Luftspalt in der Seitenansicht); Kniekehle hinten frei für 91°-Beugung.

### 4. Unterschenkel, Schienbein-Hörner, volle Waden und Stiefel (`Boots` · `calf`, `foot`, `ball`)

- **Anschlüsse & Hüllgrenzen:** Deckungsgleich an beiden 20-Punkte-Knieringen (`(2,4, ±17,8, 50)`, Radius 7,7 cm, Tiefe +7 cm); streng innerhalb `Boots.calf` (`X −16..19, |Y| 4..36, Z 10..59`) und `Boots.foot` (`X −14..27, |Y| 7..35, Z 0..23`).
- **Scharfkantiger Schienbeinkeil mit zwei spitzen Hörnern (streng nach `trupp-06.png`):**
  - Messerscharfer Mittelkiel (`X` bis `18,5 cm`), der in der Mitte tief eingeschnitten ist (`Z = 42,6 cm`) und oben links und rechts in **zwei spitze Hörner bis `Z = 54,6 cm` neben dem Knieblock** ausläuft; unten spitze Keilkante bei `Z = 18,0 cm`.
  - Dahinter sitzen dicke, plastisch abgesetzte **oxidrote Seitenflanken** (`Z 24,8–47,6 cm`).
  - **Kräftige Waden im Seiten- & Rückprofil:** Muskulöser gepolsterter Wadenschaft (`X` hinten bis `−14,2 cm`) und **dicke seitliche/hintere Waden-Panzerplatten** (`Z 21–43 cm`, unterhalb der Kniekehle), gehalten von zwei Gurten mit 3-teiligen Klemmschnallen.
- **Breite, hohe Stiefel mit geteilter Kappe & dicker Vibram-Sohle (Fotos 69–88, 113–118):**
  - **Geteilte Kappe (bündig ohne Schweben):** Vordere hohe, dick gefaste Zehenkappe (`Z 5,0–13,5 cm`) + dahinter überlappende hohe Spann-Panzerkappe (`Z 10,6–20,3 cm`) mit klarer dunkler Trennfuge dazwischen, flankiert von hohen seitlichen Knöchel-Panzerblöcken und bündiger Fersenkappe.
  - **Dicke anatomische Vibram-Sohle (5,2 cm Gesamthöhe, exakt auf `Z = 0,0000 cm`):** Breite Links-/Rechts-Fußform mit 23 abgeschrägten 1,95-cm-Stollen, angehobener Gelenkbrücke und seitlich gerippter schwerer Zwischensohle.

---

## Hüllgrenzen- und Naht-Prüfmatrix für das Blockmodell

| Slot | Nahtringe (je 20 Punkte) | Verbindliche Hüllgrenzen (cm) | Kritische Freigangsprüfung |
| --- | --- | --- | --- |
| `Helmet` | `neck` `(0, 0, 165)` | `head`: X −16..23, \|Y\| 0..26, Z 161..210 · `neck`: X −8..8, \|Y\| 0..8, Z 164..170 | Harte Schale `Z ≥ 164`, `\|Y\| ≤ 18` bis Z 174 (`clearance.py`), Nackenfreiheit über Kragen |
| `Chest` | `neck`, `waist`, `elbow_l/r` | `core`: X −28..24, \|Y\| 0..27, Z 101..163 · `neck`: X −9..9, \|Y\| 0..9, Z 150..166 · `clavicle`: X −20..19, \|Y\| 15..62, Z 139..196 · `upperarm`: X −14..14, \|Y\| 12..48, Z 122..159 · `lowerarm`: X −10..5, \|Y\| 31..46, Z 125..139 | Schulter `\|Y\| ≥ 15..31` nach Profil, mind. 2 cm Abstand zum Helm, freier Achselkeil, `M_Health` bei X −25,58 / Z 127..143 |
| `Legs` | `waist`, `knee_l/r` | `core`: X −17..21, \|Y\| 0..23, Z 83..111 · `thigh`: X −15..21, \|Y\| 0..32, Z 55..101 · `calf`: X −11..19, \|Y\| 5..31, Z 44..69 | Freie Kniekehle hinten, Knieschale schwebend vor Gelenk, kein Klemmen mit Stiefelkeil |
| `Boots` | `knee_l/r` | `calf`: X −16..19, \|Y\| 4..36, Z 10..59 · `foot`: X −14..27, \|Y\| 7..35, Z 0..23 | Aufstandsfläche exakt Z 0,0 cm, Schienbeinkeil endet über Knöchel, Absatz/Ballen getrennt |
