# Spare · Rüstung 01 Mittel · Aufbauplan und offene Ansichten

2. Januar 2027 · [Übergabe](uebergabe.md) · [KI und Quellen](ki-und-assets.md)

Dieser Aufbauplan leitet alle fehlenden Ansichten (Seite, Rücken, Draufsicht, Kragenunterseite, Plattenhalter, Gurtführung, Stiefelsohlen) für **A01 Mittel** (`Helmet`, `Chest`, `Legs`, `Boots`) aus den bestätigten Frontvorlagen ([trupp-06.png](../concept-art-figuren/trupp-06.png) ganz links, [vergleich-v3-1.webp](../concept-art-figuren/varianten/vergleich-v3-1.webp) Spalte 1 / Reihe 2) und der erweiterten Fotostudie (118 Echtfotos) ab. Zielmaßstab ist moderner Realismus auf Niveau **Helldivers 2** mit vollständig eigenen Formen.

## Verbindliche Abgrenzung (Phase 1 & 2)

- **Kein Gesicht, keine bloßen Hände, keine Haut:** Liegen außerhalb der vier Rüstungs-Slots.
- **Handschuhe (`Gloves`) separat nach Körpermaß (`12c2a4a`):** Laut MetaHuman-Entscheidung warten `Gloves` nicht mehr auf Ovids Hand, sondern richten sich später nach dem vorhandenen Körpermaß. Das aktuelle Hochmodell umfasst gezielt die vier freigegebenen Rüstungs-Slots **`Helmet`, `Chest`, `Legs` und `Boots`**.
- **Unveränderte Bestände:** `art-source/export/spare/`, `Shoulder_R` (`(16, 26, 166)` in Unreal), Skelett (70 Knochen), 20-Punkte-Nahtringe (`interfaces.json`) und Hüllgrenzen (`envelopes.json`) bleiben bis zur finalen Abnahme vollständig unangetastet.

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
  - **Dom aus großen ebenen Facetten** (12-Segment-Achteck-Facetten, oben flacher bis Z 190,4 cm, hinten tief heruntergezogen bis Z 164,6 cm, KEIN Klonkrieger-Kamm und keine glatte Bauhelm-Halbkugel), mit abgesetzten Dom-Panzerplatten, sichtbaren Fugen und einem **seitlichen Kabel links**.
  - **Kurzes, kantiges Stirn-Vordach** nur über dem vorderen Visier (`±42°`, X bis 18,93 cm, kein umlaufender Ring/Wulst).
  - **Schmaleres, tief eingelassenes Visier** (Z 173,5–178,8 cm) im Schatten des kurzen Vordachs.
  - **Nach vorn gezogener, gestufter Kinnschutz** (Z 164,4–173,2 cm) mit abgesetzter Oberlippe und tiefer dunkler Atemkerbe ganz unten.
  - **Dicke, runde, weit herausragende Trommel-Gehäuse:** Auf der **linken Seite** das große runde Kiefergehäuse (`|Y| = 15,79 cm`, `2,61 cm ≥ 2,0 cm` Reserve zur Schulter) mit metallischem Außenring und dunklem Membrankern plus das runde obere Ohrgehäuse darüber (`Z 176,4 cm`, verbunden über das seitliche Kabel mit Metallklemmen); auf der **rechten Seite** (`7a702c77`) **nur die runde obere Ohrkapsel** oberhalb des Schaftkontakts (`Z ≥ 174 cm`), während die untere rechte Anschlagwange schlank und frei bleibt (`|Y| = 11,40 cm`) und klare Plattenfugen, eine bündige Ohrmulde sowie zwei Sechskantschrauben trägt.
- **Rücken & Unterseite:**
  - Der Hinterhelm zieht tief herunter (Z ≥ 164,2 cm, Nackenbogen mittig frei für `head Y −20°` und `±35°` Kopfdrehen) und schließt bündig an den 20-Punkte-Halsring (`(0, 0, 165)`, Radius 7,2 cm, Tiefe +4 cm) an.
- **Draufsicht:**
  - Flacher facettierter Dom mit abgesetzter Mittel- und Seitenplatten-Teilung, kurzes Stirn-Vordach, links große+kleine Seitenkapsel mit Kabel, rechts schlanke Anschlagwange.

### 2. Brust, Kragen, Schultern und Rücken (`Chest` · `pelvis`, `spine_01..05`, `neck_01`, `neck_02`, `clavicle`, `upperarm`, `lowerarm`)

- **Breiter schräger Kragen ohne sichtbaren Hals + gerippter Cordura-Schulterträger (Fotos 9–12, 101–106; Vorgabe `7a702c77` `(12 / 6 / 162)` cm UE):**
  - **Zwei breite, flache helle Kragenplatten (symmetrisch links & rechts):** Steigen schräg nach außen zu den Schultern an (`Z 151,4 → 162,8 cm`) und rahmen eine dunkle V-Kehlkerbe samt kräftiger gerippter Hals-Dichtungsmanschette (`Z 153,5–165,5 cm`) ohne sichtbaren Hals ein.
  - **Bündiger gerippter Cordura-Schulterträger (`7a702c77` Variante B):** Mit exakt ebener vorderer Schaftauflage bei **`UE Y ∈ [6; 12] cm`**, **`Z ∈ [156; 166] cm`**, **`X = 12,43…12,47 cm`** (Normale ~2,3° zu `+X`, streng `≤ 10°`), **`0` Kragen-Hindernissen** und Schulterpolster (`clavicle`) erst ab `|Y| ≥ 18,41 cm > 14 cm`.
- **Front (streng nach `trupp-06.png` – kürzere, plastisch geknickte Brust, kein Fass-Bauch!):**
  - **Kürzere, plastisch geknickte V-Brust:** Zwei geknickte cremeweiße Brustplatten (`Z 133,6–152,4 cm`) mit abgeschrägter Oberkante, kräftiger nach vorn herausgearbeiteter Brust-Knickkante und V-Spitze über einer dicken **oxidroten V-Unterlage** (`Z 128,8–150,6 cm`).
  - **Schlanker dunkler Bauch statt Fass-Platten:** Unter dem kurzen V-Brustpanzer zeigt sich der athletisch taillierte, quer-gerippte dunkle Unteranzug mit schmaler dunkler Rippen-Spange bis zur dichten, unterschiedlich großen Gürteltaschenreihe samt großer rechter Hüfttasche.
- **Seitenansicht, kompakte Schultern & Achselraum (Fotos 25–28, 89–94):**
  - **Kleinere, stärker um den Arm gewölbte Schulterplatten:** Enge 2-lagige Schulterkappen (`|Y|` bis `35,16 cm`, `Z ≤ 160,28 cm`, klarer Abstand zu Warhammer und `2,10 cm` seitliche Reserve zum Helm), darunter dicke Oberarm-Panzerplatten und offener Achsel-Bewegungsraum bis zu den 20-Punkte-Ellenbogenringen (`(−2, ±40, 130)`, Radius 6,2 cm).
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
