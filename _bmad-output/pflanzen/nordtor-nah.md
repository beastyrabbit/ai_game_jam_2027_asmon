# Nordzufahrt 05 · Gezielte Nahsicht-Einzelstücke (Paar 1 & Paar 2)

Nach Freigabe des Gesamteinbaus von [Nordzufahrt 05](nordtor.md) (`1ceea542`) überarbeitet diese Einzelstück-Runde alle vier 50-cm-Nahsichtpunkte isoliert bei heller, warm-neutraler Prüfbeleuchtung (`0` blaue Pixel, jeweils **Farbe Neutral-Hell** links und **Grau ohne Normalenkarte** rechts, `1.928 × 1.004 px`), vollständig **ohne Zusatztexturen** (Gesamtbudget der Straße bleibt `<= 112 MB`).

## Paar 1 (von der 3D-Leitung abgenommen)

### 1. Kannenpflanzen (`Kannen`) · Weg vom Spielzeug-Look
![Kannenpflanzen 50 cm Farbe und Grau](bilder/Nah06_Kannen.webp)

- **Geometrie (`49.764` Dreiecke inkl. Bodenprobe/Streu; reine Kannen-B0 ~`34k`, max. UV `14,00`):** 7 Kannen in unterschiedlichen Größen und Lebensstadien — reif groß, jung klein, ungeöffnete Knospe vorn, hohe Kanne hinten, **angefressene Kanne vorn Mitte** (echte 3D-Fraßkerben an Lippe & Deckel) und **gealterte, oben verschrumpelt-vertrocknete Kanne rechts**. Jede Kanne trägt zwei 3D-Flügelleisten (`alae`) vorn, 14 feine 3D-Längsrippen und gewölbte gestielte Deckel.
- **Material (`Atlas` Q3 + Vertex Color `Col`):** Muted wildes Borneo-*Nepenthes*-Farbschema mit verzweigtem dunkelrotem Adernetz, organischer Sprenkelung, dünner durchscheinender Wand (`1 - ACTR.B`), feucht-glänzendem dunkel-ochsenblutrotem Peristom (`Col.G`, `Roughness 0,22`) und matter dunkler Trocken-/Fraß-Alterung (`Col.R`, `Roughness 0,94`).
- **Mitnahmen für den späteren Einbau:** Kleinen spitzen Falten-Überhang an der vertrockneten Kanne glätten und Trockenbereich noch feiner/rissiger ausprägen; Deckel minimal runder wölben; untere Rosettenblätter weicher biegen.

### 2. Baumpilze & nahtlose `Stelzschirm`-Rinde (`Poren` + `Stelze`)
![Baumpilze und nahtlose Stelzschirm-Rinde 50 cm Farbe und Grau](bilder/Nah06_Poren_Rinde.webp)

- **Geometrie (`72.064` Dreiecke inkl. Stammstück, max. UV `13,96`):** 7 gestaffelte, ungleich große *Ganoderma*-Konsolen mit **5–7 echten, tiefen 3D-Wülsten als Geometrie** (im Graubild ohne Normalenkarte plastisch lesbar), echten 3D-angenagten Randkerben und gefaltetem, organisch in die Rindenfurchen auslaufendem Ansatzkragen.
- **Material (`Hut_*`, `Poren_*`, `T_Borke_*` + Vertex Color `Col`):** Raue sporenstaubige Kruste mit feinen Rindenrissen und bemooster Basis (`Hut_*`, keine aufgemalten Ringe), schmutzig-verfärbte feinporige Unterseiten mit Druckstellen und einzelnen winzigen Bohrlöchern (`Poren_*`).
- **Geschlossene vertikale Rindennaht:** Umfangs-UV auf `Stelzschirm` exakt auf ganzzahlige Kachelperiode (`circ_int = 1`) gerastet → `0,000` Nahtsprung.

---

## Paar 2 (zur Sichtprüfung)

### 3. Betonausbruch nach der Technik von `bodenriss08` (`Deck` / `Platte` / `Split`)
![Betonausbruch nach bodenriss08-Technik 50 cm Farbe und Grau](bilder/Nah06_Beton_Ausbruch.webp)

- **Übernommene Technik aus `bodenriss08` (`jam/welt`, `7904739e`):** Constrained-Delaunay-Schnitt (`delaunay_2d_cdt`) entlang mehrstufig gezackter Bruchkante, **4,4 cm tiefe Voronoi-3D-Bruchwand** (`worley_3d`) mit planaren Spaltfacetten, hervortretenden Kies-Zuschlägen und Ausbruchmulden, schmale körnige Kantenabplatzung ohne weichen Vertex-Saum, trockenes Staub-/Kiesbett (`Split`), **3 größere Plattenbruchstücke** mit verwitterter Oberseite und frischen hellen Bruchflanken, **42 kantige Splittbrocken** und **260 feine Krümel** (`16.280` Dreiecke für das 1,2 × 1,2 m-Fugenstück).
- **Material & Blau-Prüfung:** Frische helle gebrochene Zementwand und Kanten über Vertex Color `Col.R` (Corner-Domain, kein Ausbluten auf die intakte Fahrbahn), trockener Mörtelstaub über `Col.G` — keine Zusatztextur. Pixelprüfung auf `Nah06_Beton_Ausbruch_col.png`: **`max(B - R) = -0,0039`**, **`0` blaue Pixel** (`B - R > 0,015`).

### 4. `Kielbaum` Brettwurzel-Rindenübergang (`Kiel`)
![Kielbaum Brettwurzel-Rindenuebergang fugenlos 50 cm Farbe und Grau](bilder/Nah06_Borke_Brettwurzel.webp)

- **Geometrie (`52.000` Dreiecke für den unteren Stamm- und Brettwurzelkörper, max. UV `3,20`):** Stamm und alle 8 hohen, gewundenen Brettwurzeln per OpenVDB-Voxel-Remesh zu **einer einzigen durchgehenden Oberfläche** verschmolzen — die harte Schnittlinie am oberen Wurzelkamm aus Stand 04/05 entfällt vollständig. Anisotrope 3D-Weidenrinden-Verschiebung läuft durchgängig vom Stamm bis in die Wurzelrippen.
- **Material & UV:** Einheitliches `Kiel`-Material statt hartem `Kiel`/`Erdhaut`-Materialwechsel; ganzzahlige Umfangs-UV (`circ_int = 2`, `0,000` vertikale Naht) mit wuchsfolgender Projektion auf steilen Brettwurzel-Flanken (`max UV ratio = 3,20`). Sanfte erdige Fußabdunklung (`Col.R`, `z = 0..0,95 m`) und gedämpftes Ritzenmoos in den Wurzelkehlen (`Col.G`). Pixelprüfung: **`max(B - R) = -0,0039`**, **`0` blaue Pixel**.

### Offene Restpunkte / Hinweise
- Die gelbe Mittellinie im nahen 50-cm-Betonbild stammt aus der 1024er-Plattenkarte (`~256 px/m`); im regulären Straßenbetrieb aus Augenhöhe (`1,68 m`) wirkt sie scharf, aus 50 cm ist die Farbkante etwas weicher als eine reine 2K-Einzelkachel.
- Alle vier Einzelstücke liegen lokal unter `Nordtor05-Nah/` vor; der Übertrag in `model05.py` und `art-source/export/plants/nord/` (inkl. der 3 kleinen Kannen-Mitnahmen und erneuter `<= 112 MB`-Budgetprüfung) erfolgt nach Abnahme von Paar 2.
