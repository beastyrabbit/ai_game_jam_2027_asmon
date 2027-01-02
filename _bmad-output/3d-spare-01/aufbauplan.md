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

- **Front & Seite (aus Vorlagen + Fotos 29–48):**
  - Kompakte, kantig-gewölbte Verbundschale mit angehobenem Mittelscheitel-Kamm und zwei seitlichen Dachkanten, die nach hinten bis zum Hinterkopf durchlaufen.
  - Breites, tief sitzendes, durchgehend dunkles Visier (Z 172–180) unter einer vorspringenden Stirnkante (`Mount_NightVision` bei X 19, Y 0, Z 184). Umlaufende dunkle Gummidichtung trennt Scheibe und Schale.
  - Seitliche Visierscharnier-Blöcke (Y ±11,6, Z 176) und darunter nach vorn geschrägte Wangen-/Filtergehäuse (X 6,65, Y ±12,2, Z 169,7), streng innerhalb des Helm-Freigangprofils (`|Y| ≤ 18` bis Z 174, `|Y| ≤ 26` ab Z 190).
  - Markante trapezförmige Kinnschale vorn (Z 164,5–171,8) mit zurückgesetzten Belüftungsschlitzen.
- **Rücken & Unterseite:**
  - Der Hinterhelm zieht schützend über den Hinterkopf (X bis −13,5), schließt aber oberhalb **Z 164,5** ab und ist im Nacken bogenförmig ausgenommen, damit Kopfneigen (`head Y −20°` in Hocke) und Kopfdrehen (`±35°`) nicht am Kragen anstoßen.
  - Darunter schließt ein weicher, dunkler Halseinsatz (`neck_02`, Radius ≤ 8,5 cm) bündig an den 20-Punkte-Halsring (`(0, 0, 165)`, Radius 7,2 cm, Tiefe +4 cm) an.
- **Draufsicht:**
  - Birnenförmig nach hinten leicht breiter, klar ablesbare Mittelrippe und seitliche Montagerinnen, symmetrische Scharnierkapseln.

### 2. Brust, Kragen, Schultern und Rücken (`Chest` · `pelvis`, `spine_01..05`, `neck_01`, `neck_02`, `clavicle`, `upperarm`, `lowerarm`)

- **Schutzkragen inkl. Unterseite (Fotos 9–12, 101–106):**
  - Segmentierter, hufeisenförmiger Schutzkragen (cremeweiß mit dunklem Polsterfutter), der vorn am Brustbein (Z 153–160,5) und seitlich am Schlüsselbein (Z 155–161,5) hochzieht, im **Nacken jedoch deutlich tiefer auf Z 154–156 abfällt** (Nackenfreigang wie bei Osprey/MTV).
  - **Unterseite des Kragens:** Kein loses Schweben – an der Unterkante sitzen ein 1,2 cm starker dunkler Polsterwulst, zwei vordere Gurtlaschen mit Schnellverschlüssen zum Brustträger und zwei hintere Riemen zum Rückenträger (analog zur flach gelegten MTV in Foto 101). Zwischen Krageninnenrand (`r ≥ 9,5`) und weichem Halsring (`r = 7,2..8,5`) bleibt umlaufend Luft für Kopfdrehungen.
- **Front (aus `trupp-06.png` & `vergleich-v3-1.webp`):**
  - **Geteilte Brustkeile:** Zwei schräg nach unten-innen laufende, stark gefaste cremeweiße Brustplatten (Z 131–153), getrennt durch eine tiefe dunkle Brustbein-Fuge (`Mount_Tags` bei X 21,6 / Y 0 / Z 151, `Mount_Badge` bei X 20,6 / Y +10 / Z 145 in Blender-Koordinaten).
  - Darunter steht eine eigenständige **oxidrote Keil-Unterplatte** (3–5 mm tiefer/breiter als die weiße Oberschale) an Unter- und Außenkante plastisch hervor.
  - Darunter dunkler, gerippter Bauchpanzer mit zwei kompakten Bauch-Traumaplatten und breitem seitlichem Kummerbund (mit Klemmschnallen vorn), der sauber zum 20-Punkte-Taillenring (`(0, 0, 106)`, Radien 12 × 16 cm) übergeht.
- **Seitenansicht & Achselraum (Fotos 25–28, 89–94):**
  - Unter den Armen bleibt ein offener, keilförmiger Bewegungsraum im dunklen Unteranzug (`upperarm`/`spine_04`).
  - Der seitliche Kummerbund umschließt die Flanken unter den Rippen und trägt dort kompakte Seitenschutzplatten mit zwei horizontalen Spanngurten.
  - **Schulter- und Oberarmschalen:** Gewölbte, facettierte cremeweiße Schulterkappe mit separater **oxidroter Unterlippe**, über breite Schulterträger-Gurte am Joch aufgehängt und streng außerhalb der Schulter-Freigangsgrenze (`|Y| ≥ 15` bei Z 139–154, `≥ 17` bei Z 162, `≥ 20` bei Z 164, `≥ 22` bei Z 170). Darunter sitzt eine eigene cremeweiße Oberarm-/Bizepsschale mit umlaufendem dunklem Haltegurt und Schnalle; der Unteranzug-Ärmel läuft nahtlos in die 20-Punkte-Ellenbogenringe (`(−2, ±40, 130)`, Radius 6,2 cm).
  - **Rechte Schultertasche / Schaftauflage (Vorgabe `db652b6` auf `jam/zielhaltung` + Präzisierung „Dritte Runde“ aus `technik/auftrag-zielhaltung.md`):** Der alte `Shoulder_R`-Punkt bei `Y = 26 cm` lag zu weit außen auf der Schulterplatte (16,5–19,6 cm Augenversatz beim Zielen). Für die neue **A01 Mittel** ist eine klar definierte, flache **Schultertasche / Schaftauflage** im Zielbereich **UE `Y = 6–20 cm, Z = 155–168 cm`** (Blender `Y = −6 bis −20 cm`) vor dem Brustkorb auf der echten Oberfläche ohne störende starre Stufen oder Kanten vorgesehen (Schaftauflage ≤ 1 cm Spalt, 0 Eindringen, Auge innerhalb 4 cm seitlich / 1,5 cm Höhe am Visier).
    - **Umsetzung im Blockmodell & Hüllgrenzen-Abgleich:** Rechts entfallen die vorstehende Brustgurt-Schnalle, jeder äußere Metallanschlag und eine starre Kragenstufe im Schaftfenster; die obere Außenkante des rechten Brustkeils ist sanft abgeflacht und geht fließend in eine flache, gerippte Gummiauflage auf dem Brust-/Schlüsselbeinträger (`spine_05`) über. **Wichtiger Technikhinweis:** `Chest.core` in `envelopes.json` endet bei `Z = 163 cm` und `Chest.clavicle` fordert ab `Z = 164 cm` `|Y| ≥ 20 cm` (`clearance.py`). Die feste Schaftauflagefläche im Blockmodell deckt deshalb den erlaubten Torsobereich bis `Z = 162,5 cm` flach ab, während der obere Bereich `Z = 163–168 cm` über dem Schlüsselbein bewusst frei von starren Kanten bleibt, damit der obere Schaftrücken ohne Durchdringung anliegt. Genauere Flächenmaße folgen nach Prüfung durch `Jam: 3D · Sturmgewehr`; bestehende Exporte und `Shoulder_R` bleiben unangetastet.
- **Rückenansicht & `M_Health`-Rückeneinheit (Fotos 107–112):**
  - Abgeleitet aus der realen UK-Virtus-DWD-Rückenstrebe und dem MTV-Rückenträger:
    - Oben verbinden zwei 5 cm breite, gepolsterte Schulterbrücken-Gurte mit Metall-Umlenkschnallen den Front- mit dem Rückenträger.
    - Zwei symmetrische, schräg gefaste cremeweiße Schulterblatt-Platten (mit schmalem oxidrotem Oberrand) rahmen mittig eine vertikale, dunkle **Wirbelsäulen-Trägerschiene** ein.
    - Direkt an dieser Trägerschiene auf `spine_04` sitzt das geschützte **Rückengehäuse für die Lebensanzeige `M_Health`**: streng an den Spielkoordinaten **X = −25,58 cm, Z = 127…143 cm, halbe Breite bis 6,4 cm**, eingefasst von zwei seitlichen Schutzstegen und mit korrektem UV0-Mapping (`UV0.U = (Z − 127) / 16`).
    - Über der Anzeige sitzt ein stabiler Bergegriff (Drag Handle) zwischen den Schulterblättern; unterhalb der Anzeige bindet ein unterer Lendenblock mit Kummerbund-Ankern und Gurtkanälen den Rückenträger an die Taille.
- **Draufsicht:**
  - Klare V-förmige Schulterlinie; Kragen bildet ein geschlossenes, hinten abgesenktes Oval um die Halsöffnung; breite Schulterträger laufen sichtbar zwischen Kragen und Schulterkappen hindurch; Rückenanzeige liegt bündig in der hinteren Rumpfkontur (`X ≥ −27,5`, innerhalb `Chest.core X ≥ −28`).

### 3. Hüfte, Oberschenkel und Knie (`Legs` · `pelvis`, `thigh`, `calf`)

- **Anschlüsse:** Deckungsgleich am 20-Punkte-Taillenring (`(0, 0, 106)`, Radien 12 × 16 cm, Tiefe −6 cm) und an beiden 20-Punkte-Knieringen unter dem Knie (`(2,4, ±17,8, 50)`, Achse `(−3, ±4, −44)`, Radius 7,7 cm, Tiefe −8 cm).
- **Hüfte & Gürtel (aus Vorlagen + Fotos 101, 111):**
  - Schwerer dunkler Einsatzgürtel mit zentraler Koppelschnalle, umlaufenden kompakten Gürteltaschen (Respektierung von `Mount_Pouches` bei `(−17,5, 0, 105)` und `Mount_Holster` bei `(0, −27, 86)` in Blender).
  - Trapezförmige cremeweiße Tiefschutz-/Leistenplatte vorn, am Gürtel über zwei breite Gurtlaschen eingehängt; hinten zweigeteilter, abgeschrägter Gesäß-/Lendenschutz über weichem Schritt-/Sitzbereich.
- **Oberschenkel & Plattenhalter (Seite & Rücken):**
  - Oben-außen sitzt eine leicht abgewinkelte Hüft-/Tasset-Schale über dem Hüftgelenk.
  - Darunter umschließt eine hohe, zweifach geknickte cremeweiße Oberschenkel-Frontplatte mit **oxidroter Unterkante** die Vorder- und Außenseite des Oberschenkels (`Z 64–92`).
  - **Rückseite Oberschenkel:** Keine starren Hinterplatten (Bewegungsfreiheit in Hocke und Lauf). Stattdessen laufen zwei 3,5 cm breite dunkle Haltegurte mit seitlichen Steckschnallen um den gerippten Unteranzug und fixieren die Oberschenkelplatte sichtbar.
- **Starre Knieschalen (Fotos 95–100):**
  - Eigenständige, sechseckig facettierte cremeweiße Knieschalen (`Z 53–64`, `X` bis `+15,5`), auf ein dunkles Cordura-Trägerpolster aufgesetzt und mit sichtbaren Ecknieten fixiert.
  - Gehalten durch zwei parallele Elastik-/Webbinggurte ober- und unterhalb der Kniekehle; die eigentliche **Kniekehle (hinter Z 55–61)** bleibt komplett frei von harten Kanten für 91°-Beugung.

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
