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
  - Facettierte, flach-kuppige Verbundschale **OHNE Mittelkamm** (klare ebene Achteck-Facetten, flaches Dachplateau bis Z 190,2 cm, deutlich abgegrenzt von jeder runden Sci-Fi-Helmschale mit Kamm).
  - Breites, hohes, durchgehend dunkles Visier (Z 172–180) unter einem nach vorn abgeschrägten Stirnschirm (`Mount_NightVision` bei X 19, Y 0, Z 184). Umlaufende dunkle Gummidichtung trennt Scheibe und Schale.
  - Markante blockige **Ohrkapseln** am Visierende (Z 176) und darunter nach vorn-außen abgeschrägte, kantige **Wangen-/Filterpods** (Z 168), streng innerhalb des Helm-Freigangprofils (`|Y| ≤ 18` bis Z 174, `|Y| ≤ 26` ab Z 190). Nach der A01-Zielhaltungsprüfung (`jam/3d-sturmgewehr` `7a702c77`) bleibt die **untere rechte Wangen-/Kinnpartie (Schaftseite, Z 164,5–170,5 cm) bewusst ca. 2 cm schlanker** als links (flach anliegende Wangenkapsel, Filterpod voll auf der linken Seite – analog zu realen taktischen Schutzmasken für Rechtsschützen), damit die Wange im Anschlag sauber anliegt, ohne in den Hinterschaft zu schneiden.
  - Kantig-trapezförmiger, nach unten leicht zulaufender Kinnschutz vorn (Z 164,5–171,6) mit zurückgesetztem Atemgitter.
- **Rücken & Unterseite:**
  - Der Hinterhelm zieht facettiert über den Hinterkopf (X bis −13,0), schließt aber oberhalb **Z 164,5** ab und ist im Nacken bogenförmig ausgenommen, damit Kopfneigen (`head Y −20°` in Hocke) und Kopfdrehen (`±35°`) nicht am Kragen anstoßen.
  - Darunter schließt ein weicher, dunkler Halseinsatz (`neck_02`, Radius ≤ 8,0 cm) bündig an den 20-Punkte-Halsring (`(0, 0, 165)`, Radius 7,2 cm, Tiefe +4 cm) an.
- **Draufsicht:**
  - Klar facettierte, kompakte Achteck-Krone mit flacher Deckplatte (kein Kamm), symmetrische Ohrkapseln und Wangenpods.

### 2. Brust, Kragen, Schultern und Rücken (`Chest` · `pelvis`, `spine_01..05`, `neck_01`, `neck_02`, `clavicle`, `upperarm`, `lowerarm`)

- **Schutzkragen inkl. Unterseite & symmetrische Schultertasche (Fotos 9–12, 101–106; Vorgabe `7a702c77` auf `jam/3d-sturmgewehr`, Variante B `12 / 6 / 162` cm UE):**
  - **Symmetrischer, integrierter Kragen:** Zentrales Kehl-Schloss und eben-facettierter vorderer Kehlschild streng innerhalb `|Y| ≤ 5,5 cm` (`Z 152,6–158,6 cm`), untere abgeschrägte Kragen-Übergangsleiste unterhalb `Z = 155,4 cm`, äußerer/hinterer Nackenkragen ab `|Y| ≥ 14,2 cm` bzw. `X ≤ 7 cm` (`Z 152,0–158,0 cm`). Beidseits optisch 100 % symmetrisch und nicht zerschnitten!
  - **Unterseite & Halsanschluss:** Ein kompakter dunkler Hals-Dichtungskragen (`|Y| ≤ 5,8 cm` vorn) schließt den Raum zwischen Kragen und Kinn sauber ab, ohne in den Schaftbereich `UE Y ∈ [6; 12] cm` einzudringen.
  - **Rechte Schultertasche / Schaftauflage (`7a702c77` Variante B, offiziell beschlossen auf `(12 / 6 / 162)` cm UE):** Exakt planare, leicht zurückgesetzte, rutschfeste Auflagefläche auf beiden Seiten bei **`UE Y ∈ [6; 12] cm`** (Abdeckung `5,9–13,6 cm`), **`Z ∈ [156; 166] cm`**, **`X = 12,4–12,8 cm`** (Normale ~2,3° zu `+X`, streng `≤ 10°`). Der gesamte Bereich `UE Y ∈ [6; 12], Z ∈ [156; 166] cm` bleibt vollständig frei von Kragen (`0` Hindernisse) und Schulterpolster (`clavicle` erst ab `|Y| ≥ 18,1 cm > 14 cm`). **Kein hochstehender Schulter-Aufsatz/Kasten** (anders als beim alten `kit.PAD`): Die Schulterplatten bleiben bewusst tief (`Z ≤ 161,3 cm`, deutlich unterhalb der Helm-Unterkante `Z ≥ 164,5 cm`) und weit außen (`|Y| ≥ 18,1 cm`), sodass zwischen rechter Schulter und gedrehtem/geneigtem Helm im Anschlag reichlich Freiraum bleibt. `Chest.core` in `envelopes.json` deckelt feste Geometrie bei `Z = 163 cm`; der Bereich `Z = 163–166 cm` bleibt komplett leer ohne Stufe. Bestehende Exporte und `Shoulder_R` bleiben unangetastet.
- **Front (streng nach `trupp-06.png` ganz links):**
  - **Geschichteter, dicker V-Brustpanzer ohne Bauch- oder Gürtellücke:** Breite, stark gefaste cremeweiße Haupt-Brustkeile (Z 131–153) über einer eigenständigen, weit vorstehenden **oxidroten V-Unterplatte** (`Mount_Tags` bei X 21,6 / Y 0 / Z 151, `Mount_Badge` bei X 20,6 / Y +10 / Z 145 in Blender-Koordinaten).
  - Darunter greifen zwei weitere überlappende, dick gefaste V-Rippen- und Bauchplatten (Z 106,8–136,4) samt Mittelkeilen **lückenlos bis direkt an den Gürtel** herunter – kein nackter Streifen über der Koppel.
- **Seitenansicht, Schultern & Achselraum (Fotos 25–28, 89–94):**
  - Unter den Armen bleibt ein offener Bewegungsraum im dunklen Unteranzug (`upperarm`/`spine_04`).
  - Flankenpanzer und kräftige Kummerbund-Seitentaschen (Z 107–125) schließen den Rumpf nahtlos bis zur vollen Gürteltaschenreihe.
  - **Breite, abstehende Schulterplatten:** Zweilagige, dicke, gebrochen-kantige Schulterpanzerung (cremeweiße Oberplatte über weit ausladender **oxidroter Unterplatte**, bis `|Y| ≈ 39 cm`, streng innerhalb `Chest.clavicle ≤ 62` und `clearance.py ≥ 18 cm`), verbunden über breite Deltoid-Träger. Darunter sitzt eine kantig-facettierte Oberarmplatte mit umlaufendem Haltegurt; der Ärmel läuft nahtlos in die 20-Punkte-Ellenbogenringe (`(−2, ±40, 130)`, Radius 6,2 cm).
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
  - Oben-außen sitzt eine dick gefaste Hüft-/Tasset-Platte über dem Hüftgelenk.
  - Darunter greift eine breite, gebrochen-kantige cremeweiße Oberschenkel-Panzerplatte mit dicker **oxidroter Unterkante** (`Z 64–92`) über das Bein.
  - **Rückseite Oberschenkel:** Keine starren Hinterplatten (Bewegungsfreiheit in Hocke und Lauf). Zwei sauber unter der Platte geführte Haltegurte mit echten 3-teiligen Klemmschnallen hinten-außen fixieren die Oberschenkelplatte ohne jedes Durchblitzen.
- **Kantig-facettierte Knieblöcke (Fotos 95–100, `trupp-06.png`):**
  - Breite, dick gefaste sechseckige Kniepanzerblöcke (`Z 52–65`, flache Front mit 45°-Pyramiden-Fase – **keine runden Kuppeln**) auf dunklem Trägerpolster mit 4 Ecknieten.
  - Gehalten durch zwei parallele Gurte ober- und unterhalb der Kniekehle; die eigentliche **Kniekehle (hinter Z 55–61)** bleibt komplett frei für 91°-Beugung.

### 4. Unterschenkel, Schienbeinkeile und Stiefel (`Boots` · `calf`, `foot`, `ball`)

- **Anschlüsse & Hüllgrenzen:** Deckungsgleich an beiden 20-Punkte-Knieringen (`(2,4, ±17,8, 50)`, Radius 7,7 cm, Tiefe +7 cm); streng innerhalb `Boots.calf` (`X −16..19, |Y| 4..36, Z 10..59`) und `Boots.foot` (`X −14..27, |Y| 7..35, Z 0..23`).
- **Spitz zulaufende Schienbeinkeile (aus `trupp-06.png` & `vergleich-v3-1.webp`, Fotos 95–96):**
  - Markante V-Kerbe an der Oberkante (`Z 44–50`), die unterhalb der Knieschale Platz lässt und optisch die Kniekappe aufnimmt.
  - Kräftiger, ausgeprägter Mittelgrat läuft vorn spitz keilförmig nach unten bis **Z 17–18** (klar über dem Knöchel-Biegebereich!).
  - Beiderseits flankiert von abgesetzten **oxidroten Seitenkeilen** (`Z 22–41`), die in die cremeweiße Frontschale eingreifen.
  - **Rückseite Wade & Halterung:** Dunkler Stiefel-/Wadenschaft mit gerippter Fersenbeuge; zwei horizontale dunkle Haltegurte mit außenliegenden Schnellverschlüssen (`Z 25` und `Z 40`) ziehen die starre Keilschale fest an den Unterschenkel. Hintere Schaftkante fällt oben nach hinten ab (`Z ≤ 46`), um die Kniekehle beim Hocken nicht einzuklemmen.
- **Spann, Knöchel und Stiefelkörper (Fotos 69–88):**
  - Über dem Knöchel (`Z 11–18`) liegt eine flexible, quer gerippte dunkle Spannfalte mit zwei schmalen cremeweißen Überlappungs-Spangen (wie bei Panzer-Riot-Schützern), damit der Fuß bei `foot −29°` ungehindert abrollt.
  - Kräftige, mehrflächige cremeweiße Zehen-Panzerkappe über dunklem Zehen-Gummirand (Foxing), seitlich flankiert von dunklen Knöchel-Schutzpolstern und einer formstabilen, hochgezogenen Fersenkappe mit Achillessehnen-Aussparung.
- **Profilsohle / Stollenaufbau (Fotos 77–80, 113–118):**
  - Aufstandsfläche plan auf **Z = 0,0 cm** (keine künstliche Bodenverschiebung im Render nötig).
  - Zweigeteilte Vibram-inspirierte Profilsohle: massiver **Fersenblock** (`X −11,5..−2,5`) mit klarer vorderer Absatzstufe (Heel Breast), eingezogene, um 1,2 cm angehobene **Mittelfuß-Gelenkbrücke (Shank)** (`X −2,5..+5,0`) und breiter **Vorfuß-/Ballenblock** (`X +5,0..+21,5`) mit leicht angehobener Abrollspitze (`X +21,5..+24,5`).
  - Sichtbar ausmodellierte 1,0–1,4 cm tiefe Randstollen, schräge Ablaufrillen und Mittelblöcke (keine glatte Sohlenbox).

---

## Hüllgrenzen- und Naht-Prüfmatrix für das Blockmodell

| Slot | Nahtringe (je 20 Punkte) | Verbindliche Hüllgrenzen (cm) | Kritische Freigangsprüfung |
| --- | --- | --- | --- |
| `Helmet` | `neck` `(0, 0, 165)` | `head`: X −16..23, \|Y\| 0..26, Z 161..210 · `neck`: X −8..8, \|Y\| 0..8, Z 164..170 | Harte Schale `Z ≥ 164`, `\|Y\| ≤ 18` bis Z 174 (`clearance.py`), Nackenfreiheit über Kragen |
| `Chest` | `neck`, `waist`, `elbow_l/r` | `core`: X −28..24, \|Y\| 0..27, Z 101..163 · `neck`: X −9..9, \|Y\| 0..9, Z 150..166 · `clavicle`: X −20..19, \|Y\| 15..62, Z 139..196 · `upperarm`: X −14..14, \|Y\| 12..48, Z 122..159 · `lowerarm`: X −10..5, \|Y\| 31..46, Z 125..139 | Schulter `\|Y\| ≥ 15..31` nach Profil, mind. 2 cm Abstand zum Helm, freier Achselkeil, `M_Health` bei X −25,58 / Z 127..143 |
| `Legs` | `waist`, `knee_l/r` | `core`: X −17..21, \|Y\| 0..23, Z 83..111 · `thigh`: X −15..21, \|Y\| 0..32, Z 55..101 · `calf`: X −11..19, \|Y\| 5..31, Z 44..69 | Freie Kniekehle hinten, Knieschale schwebend vor Gelenk, kein Klemmen mit Stiefelkeil |
| `Boots` | `knee_l/r` | `calf`: X −16..19, \|Y\| 4..36, Z 10..59 · `foot`: X −14..27, \|Y\| 7..35, Z 0..23 | Aufstandsfläche exakt Z 0,0 cm, Schienbeinkeil endet über Knöchel, Absatz/Ballen getrennt |
