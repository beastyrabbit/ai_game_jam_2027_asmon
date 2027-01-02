# Spucker (Käfer A4 / Beetle Spitter) · Vorbereitung Phase 1

Verbindlicher Anatomie-, Maß-, Platz- und Materialplan vor dem Hochmodell und Backen. Alle Referenzen, Budgets und technischen Schnittstellen sind gegen `AGENTS.md`, `_bmad-output/technik/qualitaet-modelle.md`, `a4/vorlage.webp`, `Beetle_Spitter.json` und `jam/3d-leitung:_bmad-output/3d-leitung/gegnergroesse.md` abgeglichen.

---

## 1. Fotostudie und Erkenntnisse aus Anleitungen

Aus über 30 gesichteten Naturfotos (Links in [ki-und-assets.md](ki-und-assets.md)) ergeben sich folgende konkrete Bauvorgaben:

| Bauteil / Werkstoff | Beobachtung an echten Fotos | Umsetzung am Spucker A4 |
| --- | --- | --- |
| **Schwerer Käferrumpf & Brustschild** (*Oryctes nasicornis*, *Dynastes hercules*, *Carabus*) | Dickes, stark gewölbtes Pronotum mit umgeschlagenem Schutzrand überlappt den vorderen Flügeldecken-Ansatz. Unterseite und Hüftpfannen sind dunkel, tief eingeschnitten und faserig-chitinig. | Kompakter, bodennaher, gedrungener Brust-/Hinterleibskern mit dunklen, tief eingelassenen Gelenkpfannen. Die Rückenplatten liegen schützend **auf** dem Rumpf, schweben nie und schließen den vorderen Kragen sauber an den Kopfansatz an. |
| **Geschichteter Kalkstein-Panzer** (*Limestone strata*, *Limestone pavement*) | Sedimentplatten haben unregelmäßige Schichtdicken, klare Überhänge mit echten Schattenkanten und kantige Querbrüche. Verwitterte Oberseiten sind kreidig-matt und leicht abgerieben, Bruchkanten gestuft und versetzt. | Drei überlappende Schichtstufen je linker/rechter Flügelhälfte (`vane_l/r`) plus schwere kalkige Schienbein- und Oberschenkel-Manschetten. Alle großen Schichtstufen, Untergriffe und tiefen Risse als echte Geometrie, keine aufgemalten Linien. |
| **Moos in feuchten Fugen** (*Rantree Moss*, *Berdorf* Felsfugen) | Moos siedelt ausschließlich in feuchten Spalten, unter Plattenüberhängen und in geschützten Mulden – niemals als gleichmäßiger Teppich auf trockenen exponierten Graten. | Kein eingebranntes Einheitsmoos in der Farbkarte. Dynamische Moos-/Schmutz-Maskierung über deterministischen Startwert je Tier (identisch auf allen Clients), inkl. kahlen Tieren ohne Moos. |
| **Aufgeblähter durchscheinender Kehlsack** (*Hyla arborea*, *Hyla cinerea*, *Fregata magnificens*) | Im Ruhezustand liegt der Sack kompakt und leicht gefaltet unter dem Kinnkragen; aufgebläht spannt er sich birnen-/ballonförmig nach vorn-unten, mit feuchten Glanzlichtern, radialen Spannungsrippen und warmem durchscheinendem Licht (SSS) über dunkleren Gefäßbahnen. | Ein einziger bernsteinfarbener Kehlsack an `organ`, fest verankert in einer fleischig-chitinigen Halswurzel unterhalb der Hornmündung. Klar getrennt von den rauen Kalkplatten durch glatte, feucht gespannte Membran und sichtbares Innenleuchten. |
| **Organische Hornmündung** (*Craterellus cornucopioides*) | Kein glatt gedrehter Blechtrichter: unregelmäßige Längsrippen ziehen vom engen Hals bis zum leicht gewellten, verdickten, nach außen umgeschlagenen Rand; im Inneren radiale Falten und tiefe Kehle. | Schräg nach vorn-oben gerichteter gerippter Horntrichter (`direction ≈ (0.80, 0, 0.60)`), dickwandiger organischer Rand, tiefer gerippter Innenkelch mit muskulären Schließklappen (`tusk_l/r`), die sich erst kurz vor dem Schuss öffnen. |
| **Geäderte Blattfühler** (*Melolontha*, flabellate Antenne) | Schlanker gegliederter Hornstiel mit asymmetrisch aufgefächerten, dünnen, gerippten Lamellenblättern; seitlich-oben am Kopf verankert mit freiem Schwenkraum. | Kurze, kräftige Stiele an `fan_l/r` hinter dem Hornansatz mit klar modellierten Blattfächern und plastischen Rippen – frei von Augen und vorderer Flügelkante. |
| **Dunkle Chitin-Beingelenke & Klauenfüße** (*Carabus*, *Oryctes*) | Hüfte, Knie und Sprunggelenk liegen als dunkle, harte Gelenkkugeln mit faltiger Gelenkhaut zwischen den Panzersegmenten. Schienbeine tragen grobe Kanten/Sporne, Füße greifen flächig über gespreizte Krallen. | Genau 3 Paar schwere Beine in 6 klar getrennten dunklen Sollbruch-Pfannen; breite, dreizehige Klauenfüße flächig auf `Z = 0` für bodennahen, massiven Stand. |

### Übernommene Praxis aus Anleitungen & 3D-Leitung-Wissen
1. **Getrennte Platten statt eines weichen Klumpens**: Überlappende Chitin-/Kalksteinplatten werden im Blockout und Hochmodell als getrennte Körper mit echter Wandstärke (Solidify/Volumen) und echten Untergriffen gebaut (`wissen/chitin.md`). Gleichmäßige „gefräste“ Stufen vermeiden; Schichten enden an Brüchen versetzt.
2. **Tiefe zuerst im Graubild prüfen**: Jede Form muss im reinen Graubild ohne Normalenkarte Tiefe, Bruchkanten und klare Werkstoffgrenzen zeigen (`qualitaet-modelle.md`, Läufer-03-Urteil).
3. **Kehlsack-Shading (UE5)**: Geschlossenes wasserdichtes Netz mit Subsurface-Shading, echter gebackener Dickekarte (ARCT-Alpha) und feiner Ader-Maske; feuchte niedrige Rauheit (`0.14–0.24`) gegen extrem matte Kalksteinplatten (`0.75–0.92`).

---

## 2. Formtreue zu `a4/vorlage.webp` und Abgrenzung zu Helldivers 2

- **Silhouette (verbindlich nach `a4/vorlage.webp`):** Tiefer, gedrungener, schwerer sechsbeiniger Körper mit stark nach vorn verlagerter Brust-/Schultermasse, nach vorn-oben aufragender organischer Hornmündung, direkt darunter sitzendem **einzelnen** bernsteinfarbenen Kehlsack, kurzen Blattfühlern dahinter und einem dachziegelartig nach hinten abfallenden geschichteten Kalkstein-Flügelpanzer.
- **Abgrenzung zu Helldivers 2:** Maßstab für Materialrealismus, Schichtdicke, Schmutz und Abnutzung ist *Helldivers 2* – **keine** Kopie von Formen oder Proportionen. Im Gegensatz zum hochbeinigen Bile Titan oder dem hecklastigen Bile Spewer trägt unser Spucker einen niedrigen, kompakten Käferkörper auf breiten gepanzerten Klauenfüßen, eine nach oben gerichtete Trichtermündung und seine leuchtende Schwachstelle **vorn an der Kehle**.
- **Lesbarkeit im Kampf:** Schwachstelle (bernsteinfarbener Kehlsack) ist von vorn und schräg seitlich klar sichtbar und bläht sich während `Spit` deutlich auf (`+43 %` Volumen). Augen (`lid_l/r`) sind dunkel und leuchten **nicht**. Trefferflüssigkeit ist niemals rot (Bernstein/Gelbgrün).

---

## 3. Technische Schnittstelle: Skelett, Maße, Abtrennteile & Clips

Alle bestehenden Exporte unter `art-source/export/beetle_spitter/` bleiben unangetastet. Das neue Modell übernimmt 1:1 die Koordinaten, Knochennamen, Hierarchie und Zeitmarken aus `Beetle_Spitter.json` (Einheit: **cm**, `+X` vorn, `+Y` links, `+Z` oben, Skalierung `1.08` gegenüber Basis-Läufer):

### 3.1 Gesamtmaße (Ruhepose)
- **Gesamtlänge (X):** ca. `270–280 cm` (Hinterzehen ca. `-132 cm` bis vorderer Hornlippenrand ca. `+142 cm`)
- **Gesamtbreite (Y):** ca. `230–240 cm` über die mittleren Beine/Füße (Körperkern ca. `105 cm` breit)
- **Gesamthöhe (Z):** Standfläche `Z = 0.0 cm`, Rückenscheitel der Flügelplatten ca. `118–124 cm`, oberer Rand der Hornmündung ca. `158–164 cm`
- **Feste Bezugspunkte (`Beetle_Spitter.json`):**
  - Mündungslippe (`lip_cm_rest`): `[114.91, 0.0, 131.54]` cm (Abschusszeitpunkt in `Spit` exakt bei Frame 26)
  - Schwachstelle (`weak_spot_cm_rest`): `[76.68, 0.0, 71.28]` cm (Zentrum des Kehlsacks an `organ`)

### 3.2 Exakte 51 Knochen (unverändert)
- **Zentrum (7):** `root` → `body` → `chest` → `head` → `jaw`; `body` → `tail`; `body` → `organ`
- **Gepaarte Kopf-/Rückenknochen (8):** `vane_l/r` (Parent `body`), `tusk_l/r` (Parent `head`, steuert die beiden muskulären Mündungsklappen), `lid_l/r` (Parent `head`, Augenlider), `fan_l/r` (Parent `head`, Blattfühler)
- **Gepaarte Beine (36 = 3 Paare × 2 Seiten × 6 Knochen):**
  - `front_{femur,tibia,foot,toe0,toe1,toe2}_{l,r}` (Parent `chest`)
  - `mid_{femur,tibia,foot,toe0,toe1,toe2}_{l,r}` (Parent `body`)
  - `rear_{femur,tibia,foot,toe0,toe1,toe2}_{l,r}` (Parent `tail`)

### 3.3 Exakte 8 Abtrennteile (`parts`) und Sollbruch-Pivots
| Abtrennteil | Sollbruch-Pivot (cm) | Knochen / Schutz |
| --- | --- | --- |
| `front_leg_l` / `front_leg_r` | `[37.8, ±47.5, 47.5]` | `front_femur_l/r` – dunkle, tief abgesetzte Schulter-Gelenkpfanne |
| `mid_leg_l` / `mid_leg_r` | `[-10.8, ±34.6, 49.7]` | `mid_femur_l/r` – klar getrennt zwischen Vorder- und Hinterhüfte (Abstand ~49 cm in X) |
| `rear_leg_l` / `rear_leg_r` | `[-59.4, ±29.2, 52.9]` | `rear_femur_l/r` – hintere Hüftpfanne unter dem hinteren Flügelsaum |
| `vane_l` / `vane_r` | `[36.7, ±21.6, 62.6]` | `vane_l/r` – linke/rechte geschichtete Kalkstein-Flügelhälfte über dunkler Rückenscharnier-Pfanne |

### 3.4 Exakte 11 Animations-Clips und Extremprüfungen
`Idle` (144, Loop), `Walk` (28, Loop, 116 cm/s), `Run` (14, Loop, 531 cm/s), `Spit` (45, Abschuss Frame 26, Kehlsack `inflate = 1.0` bei Frame 24 mit +43 % Aufblähung, Mündungsklappen `valve = 76°`, Kopf `-11°`, Brust `-4°`, Fühler `+16°`), `HitFront` (12), `HitLeft` (12), `HitRight` (12), `Stagger` (30, offene Schwachstelle), `Death` (45, bleibt am Boden liegen), `Blink` (9, lokal additiv Frame 0, `lid_l/r`), `Snap` (26, lokal additiv Frame 0, `tusk_l/r`).

**Kollisionsfreie Zonen im Blockmodell bereits verifiziert:**
- Zwischen `front`, `mid` und `rear` Oberschenkeln/Manschetten bleibt bei `Walk`/`Run`-Extremen freier Schwenkraum ohne Schnitt.
- Der aufgeblähte Kehlsack (`Spit` Frame 24, ×1,43 um `[76.7, 0.0, 85.3]`) schneidet weder die vorderen Oberschenkel/Hüften noch die untere Hornlippe oder den Boden.
- Die Blattfühler (`fan_l/r`) schwingen bei `fan_lift +16°` und `Run` frei hinter dem Hornhals, ohne die vordere Flügelkante oder Augen zu treffen.

---

## 4. Platz-, Netz- und Materialplan (neue Main-Regeln & Fall 3)

### 4.1 Geometrie-Budget (Phase 2 Zielwerte)
- **Hochmodell (lokal, nicht ins Repo):** mehrere Millionen Dreiecke mit CC0-Scan-Verschiebung (groß/mittel/fein), echten tiefen Rissen, Schichtbrüchen, Fugen, Kantenfasen und Hautfalten.
- **Spielmodell-Nahstufe (LOD0):** Ziel **75.000 bis 95.000 Dreiecke** (innerhalb der Richtgröße 60.000–100.000 für normale Gegner). Keine sichtbar eckigen Umrisse; tiefe Risse, Schichtstufen und Untergriffe bleiben als echte Geometrie im LOD0 erhalten.
- **Fernstufen:** LOD1 ~35.000, LOD2 ~14.000, LOD3 ~4.500 Dreiecke.
- **Abtrennteile (`SM_Beetle_Spitter_*`):** je Bein ~3.500–4.500 Dreiecke, je Flügelhälfte ~6.000–8.000 Dreiecke, eigener geschlossener Bruchansatz an der Sollbruchstelle.

### 4.2 Textur- und Speicherbudget nach Fall 3 (`gegnergroesse.md`)
- **Keine Varianten mit eigenen Kartensätzen:** Ätzspucker und Biom-Varianten (Landezone, Urwaldstraße, Sumpf) teilen sich die Spucker-Karten und unterscheiden sich ausschließlich über Masken, Farbton/Abnutzung, dynamischen Startwert (Moos/Schmutz), optionale kleine Zusatzteile und Größe.
- **Zwei Materialplätze + gemeinsame Detailkarten:**

| Materialplatz | Bereich | Zielauflösung (Standard / Fall 3) | Kartenbelegung (JSON-geführt) |
| --- | --- | --- | --- |
| `M_Spucker_Kopf` | Hornmündung (außen/innen), Mündungsklappen, Kehlsack, Blattfühler, Augen, Lider, Halskragen | **2048 × 2048** (bleibt in Fall 3 **voll**) | `BaseColor` (sRGB), `Normal` (linear, DirectX -Y), `ARCT` (linear: AO, Roughness, Curvature, Thickness) |
| `M_Spucker_Koerper` | Geschichtete Kalkstein-Flügelplatten, Rumpfpanzer, 6 gepanzerte Beine, Gelenkpfannen, Klauen | **2048 × 2048** gebacken, **1024 × 1024** sauber vorbereitet für Fall 3 | `BaseColor` (sRGB), `Normal` (linear, DirectX -Y), `ARCT` (linear: AO, Roughness, Curvature, Thickness), `Mask` (R: Kalk/Chitin, G: Moos-Fugen-Eignung, B: Schmutz/Abnutzung) |
| **Gemeinsame Detailkarten** (geteilt mit Läufer/Käferfamilie) | Feine Kalkporen, Chitin-Kratzer, Hornriefen, Moospolster, Kehlsack-Adern | **512 × 512** kachelnd (1 gemeinsamer Satz für alle Gegner) | Detail-Normal + Detail-Roughness/Height je Werkstoff, maskengesteuert und kantenfrei von 50 cm bis 2 m |

- **Geschätzter gepackter Platz (Fall 3, BC1/BC3/BC5 + Deflate):** `M_Spucker_Kopf` (2048) ~8,5 MB + `M_Spucker_Koerper` (1024) ~2,2 MB + Anteil geteilte Detailkarten (~0 MB Aufschlag) ≈ **10,7 MB Karten** (im Soll von `gegnergroesse.md`).

### 4.3 Werkstoff-Trennung (jeder Werkstoff eigenständig, kein Plastikglanz)

| Werkstoff | Grundton (Basis-Biom) | Rauheit | Metall | Besonderheiten & Abnutzung |
| --- | --- | --- | --- | --- |
| **Kalkstein-Platten** (Flügel, Beinmanschetten, Kopfschild) | Verwittertes Kalkgrau bis warmes Ocker-Beige | `0.74 – 0.92` (strikt matt) | `0.0` | Kreidig helle Abriebkanten, dunkler Schmutz tief in echten Geometrierissen, keine glänzende Lackschicht. |
| **Dunkles Chitin** (Gelenkpfannen, Rumpf, Knie, Klauen) | Tiefes Umbra bis Anthrazit-Schwarz | `0.32 – 0.50` (Klauen `0.24 – 0.36`) | `0.0` | Abgegriffene Gelenkkanten leicht glatter, tiefe Gelenkfalten staubig-matt (`0.70+`), klare Trennung zur Kalkplatte. |
| **Hornmündung** (außen & Lippe / innen) | Außen warmes Hornbraun-Beige; innen dunkleres fleischiges Ocker-Braun | Außen `0.48 – 0.68`, innen `0.26 – 0.42` | `0.0` | Längsriefen und Wachstumsringe an der Außenseite; feuchter, leicht schleimiger Glanz nur tief im Innenkelch. |
| **Kehlsack (Schwachstelle)** | Leuchtendes Bernstein-Gold mit dunkleren Gefäßfäden | `0.14 – 0.24` (feucht gespannt) | `0.0` | Subsurface Scattering + Dickekarte (ARCT-A) + Emissive-Puls beim Aufblähen (`Spit`); einziges leuchtendes Element. |
| **Blattfühler** (`fan_l/r`) | Dunkler Hornstiel, halbmatte ockerbraune Lamellen mit dunklen Adern | Stiel `0.40 – 0.52`, Lamelle `0.50 – 0.68` | `0.0` | Leichtes Subsurface an dünnen Blattspitzen, plastische Rippengeometrie. |
| **Augen & Lider** | Tiefdunkles Schwarzbraun (Facetten), kalkig-hornige Lider | Auge `0.08 – 0.14`, Lid `0.62 – 0.78` | `0.0` | Kein Eigenleuchten, scharfer kleiner Glanzpunkt auf dunkler Hornhaut. |
| **Dynamisches Moos & Schmutz** | Gedämpftes Oliv-/Waldmoos, erdiger Bodenschlamm an Füßen | `0.86 – 0.96` (völlig matt) | `0.0` | Gesteuert über deterministischen Startwert je Tier (alle Clients identisch): Position/Deckung in Fugen und Unterseiten, inkl. moosfreier Tiere. |
