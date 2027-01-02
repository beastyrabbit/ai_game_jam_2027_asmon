# Schrotflinte („04 Schleuse“ / „Door Opener“) · Vorbereitung Phase 1

Stand: 2. Januar 2027 · Branch: `jam/3d-schrotflinte`  
Quellen & Fotostudie: [ki-und-assets.md](ki-und-assets.md) · Übergabe: [uebergabe.md](uebergabe.md)  
Maßstab: **Helldivers 2** (moderner, realistischer Third-Person-Shooter) im gestalterischen Verbund mit **Spare A01** und **Sturmgewehr**, ohne Übernahme fremder Formen, Zeichen oder Rüstungen.

## 1. Technische Vorgaben aus dem Bestand (unverändert zu übernehmen)

Ausgelesen per `git show` aus `origin/jam/modelle` (`1dee9846`: `art-source/export/schleuse/Schleuse.json`, `checks.json`, `art-source/weapons/service/schleuse.py`, `art-source/export/spare/modules/sizes.json`, `_bmad-output/modelle/stand.md`) sowie `origin/jam/spiel` (`0b494ba2`: `game/Content/Data/weapons.json`, `game/tools/import_manifest.json`). Bestehende Exporte unter `art-source/export/schleuse/` werden in Phase 1 nicht berührt.

### Spielwerte & Identität
- **Entwurf / Spielname:** Entwurf 04 „Schleuse“, im Spiel „Door Opener“ (`item_id`: `schrotflinte`).
- **Bauart:** Schwere taktische **Zwillingslauf-Pump-Action-Schrotflinte** (Side-by-Side-Doppellauf) mit 6-Schuss-Wechselkassette von unten, beweglichem Pump-Vorderschaft (`bolt`), 5 dekorativen Reservepatronen in Kolbenschlaufen (`loops`) und seitlicher Munitionsanzeige (`Ammo_Schleuse`, `M_Ammo_Schleuse`, Parameter `Fill = saturate(rounds / 6)`, `UV0.x < Fill`).
- **Werte (`weapons.json` / `Schleuse.json`):** 6 Schuss, 95 Schuss/min, 8 Kugeln/Schuss, Nachladen 2,40 s (`insert_fraction = 0,65` → 1,56 s).

### Koordinatensystem & Hüllmaße
- **Blender (cm, rechtshändig):** `+X` nach vorn (Mündung), `+Y` nach links, `+Z` nach oben; Ursprung `(0, 0, 0)` = `Grip_R`.
- **Unreal 5.9 (cm, linkshändig):** `+X` nach vorn, `+Y` nach rechts (`Y_UE = -Y_Blender`), `+Z` nach oben.
- **Bestehende Gesamtmaße (`ue_bounds_cm`):** `min = [-33,684; -5,275; -11,200]`, `max = [51,000; +5,275; +11,060]`, Größe **84,68 × 10,55 × 22,26 cm**.
- **Aufhebebox (`pickup_collision`):** Zentrum `[8,658; 0,0; -0,070] cm`, Halbausdehnungen `[43,342; 6,275; 12,130] cm` (entspricht `X ∈ [-34,68; +52,00]`, `Y ∈ [-6,27; +6,27]`, `Z ∈ [-12,20; +12,06] cm`). Das neue Modell bleibt innerhalb der bestehenden `ue_bounds_cm` bzw. strikt in `pickup_collision`.

### Skelett · 8 Knochen (exakt beibehalten)
Alle Kindknochen hängen an `root`, Ausrichtung `+2 cm` entlang `+X`, Up `(0, 0, 1)`.

| Knochen | Zugeordneter Mesh-Name | Kopfposition Blender (cm) | Ausblendbar (`removable_bones`) | Bewegt | Baugruppe im Neubau v2 |
| --- | --- | --- | :---: | :---: | --- |
| `root` | `Schleuse_Body` (+ `Ammo_Schleuse`) | `(0,00; 0,00; 0,00)` | Nein | Nein | Systemkasten mit abgeschrägten hellen Schutzplatten, Auswurffenster-Tasche, Zwillingsläufen, gelochtem Hitzeschild, Laufklemmen, unterem Führungsrohr, Lade-/Magazinschacht mit gefaster Kante, Pistolengriff, Abzugsbügel, Visiersockel, Munitionsanzeige-Rahmen |
| `bolt` | `Schleuse_Bolt` | `(25,00; 0,00; 1,30)` | Nein | **Ja** | Geriffelter Polymer-Pumpvorderschaft, doppelte blanke Stahl-Repetierschienen (Action Bars) und gekoppelter sichtbarer Verschlussblock im rechten Auswurffenster (`pump_travel_cm = 3,35 cm`) |
| `trigger` | `Schleuse_Trigger` | `(3,10; 0,00; 0,80)` | Nein | **Ja** | Geformtes Abzugszüngel (`+0,23 rad` um Y) |
| `magazine` | `Schleuse_Magazine` | `(10,04; 0,00; -0,55)` | Ja | **Ja** | 6-Schuss-Wechselkassette mit griffigem Bodenstück/Schuh, Verriegelungsklinke und sichtbaren Patronenfenstern im oberen Einschub |
| `loops` | `Schleuse_Loops` | `(-18,00; 0,00; 4,00)` | Ja | Nein | 5 Reservepatronen (gerippte rote Hülsen + Messingböden) in verschraubter/genieteter Halterschiene am linken Kolben (`magazin-schlaufe`) |
| `sight` | `Schleuse_Sight` | `(2,65; 0,00; 9,92)` | Ja | Nein | Geschütztes Ringvisier hinten (Seitenwangen + Diopter) und geschütztes Korn vorn auf dem Mündungssteg |
| `stock` | `Schleuse_Stock` | `(-9,00; 0,00; 4,40)` | Ja | Nein | Verstärkter Polymer-Kolben mit Wangenauflage, belüfteter Gummischaftkappe (2 versenkte Schrauben) und Charm-/Riemenöse |
| `bells` | `Schleuse_Bells` | `(42,00; 0,00; 5,88)` | Ja | Nein | Zwillings-Breacher-Mündungsaufsätze mit gezahnter Abstandskrone, radialen Gasports und Laufbrücke |

### Anschlüsse (Sockets) · 13 Punkte (exakt beibehalten)

| Socket | Knochen | UE-Position (cm) | Blender-Position (cm) | Rotation (UE xyzw / Blender) | Flächenbezug im Blockmodell |
| --- | --- | --- | --- | --- | --- |
| `Grip_R` | `root` | `(0,00; 0,00; 0,00)` | `(0,00; 0,00; 0,00)` | Identität | Griffursprung rechte Hand am Pistolengriff |
| `Foregrip_L` | `bolt` | `(26,25; +2,44; -2,02)` | `(26,25; -2,44; -2,02)` | Identität | Linke Handfläche unten/außen am bewegten Pump-Vorderschaft |
| `Stock` | `root` | `(-33,54; -2,38; -4,25)` | `(-33,54; +2,38; -4,25)` | `(0; 0; 0,06105; 0,99813)` / `Z -7°` | Rückfläche der Gummischaftkappe an Spares Schulter |
| `Muzzle` | `bells` | `(51,00; 0,00; 5,88)` | `(51,00; 0,00; 5,88)` | Identität | Zentrale Ballistik-Mündung zwischen beiden Läufen |
| `Muzzle_L` | `bells` | `(51,00; -2,44; 5,88)` | `(51,00; +2,44; 5,88)` | Identität | Linke Laufmündung (Mündungsfeuer / Rauch) |
| `Muzzle_R` | `bells` | `(51,00; +2,44; 5,88)` | `(51,00; -2,44; 5,88)` | Identität | Rechte Laufmündung (Mündungsfeuer / Rauch) |
| `Eject` | `root` | `(10,00; +4,45; 6,51)` | `(10,00; -4,45; 6,51)` | Identität | Rechtes Auswurffenster (Hülsenauswurf) |
| `Sight` | `root` | `(2,65; 0,00; 9,92)` | `(2,65; 0,00; 9,92)` | Identität | Oberer Visiersockel / Picatinny-Sitz |
| `Magazine` | `magazine` | `(10,04; -2,84; -0,83)` | `(10,04; +2,84; -0,83)` | Identität | Linke Flanke der bewegten Kassette |
| `MagTarget` | `root` | `(10,04; 0,00; -2,66)` | `(10,04; 0,00; -2,66)` | Identität | Festes Ziel der Hand am unteren Kassettenboden |
| `Charm` | `stock` | `(-28,13; -3,18; -1,34)` | `(-28,13; +3,18; -1,34)` | Identität | Messing-/Stahl-Öse links am Kolben |
| `Seal` | `root` | `(8,30; -4,45; 6,25)` | `(8,30; +4,45; 6,25)` | Identität | Siegel-Auflagefläche links am Systemkasten |
| `ShellLoop` | `stock` | `(-18,50; -2,75; 4,00)` | `(-18,50; +2,75; 4,00)` | Identität | Befestigungsmitte der abnehmbaren Kolbenschlaufe |

### Zeitmarken und Bewegungskurven (30 fps, exakt beibehalten)
- **`AS_Schleuse_Fire` (0,60 s · 19 Bilder `0..18`):**
  - `shot = 0,00 s`, `kick = 0,0667 s` (Abzug max. `+0,23 rad`), `draw = 0,17 s` (Pumpzug beginnt), `eject = 0,30 s` (Hülsenauswurf), `open = 0,34 s` (`bolt` voll hinten bei `-3,35 cm`), `lock = 0,52 s` (`bolt` wieder vorn), `reset = 0,60 s`.
- **`AS_Schleuse_Reload` (2,40 s · 73 Bilder `0..72`):**
  - `release = 0,36 s`, `clear = 0,66 s`, `exchange = 0,96 s` (Kassette maximal abgesenkt `-16,2 cm Z`, seitlicher Bogen `+5,6 cm`), `insert = 1,56 s` (`0,65 × 2,40 s`), `draw = 1,74 s`, `open = 1,98 s` (`bolt` voll hinten `-3,35 cm`), `lock = 2,25 s`, `ready = 2,40 s`.

## 2. Passung zu Spare A01 (Hände und Schulter)

Geprüft gegen `art-source/export/spare/modules/sizes.json` (`Weapon_R`, `Palm_L`, `Shoulder_R`) und `art-source/export/schleuse/checks.json` (`origin/jam/modelle`):
- **`Shoulder_R` bleibt unverändert** (`[16,0; 26,0; 166,0] cm` UE auf `clavicle_r`). Die gedrehte Zielhaltung entsteht im C++-Code (`technik/auftrag-zielhaltung.md`); Fingerwinkel-Arbeit wird nicht gegen `Jam: 3D · Sturmgewehr` gedoppelt.
- **Armreichweiten am Bestand (`checks.json`):**
  - Rechter Arm (`Grip_R`): `39,11 cm` von max. `47,72 cm` (`8,61 cm` Reserve).
  - Linker Arm in Ruhe (`Foregrip_L`): `44,93 cm` von max. `47,72 cm` (`2,79 cm` Reserve — deutlich entspannter als beim Sturmgewehr mit `~0,5–0,6 cm`).
  - Linker Arm in Pumpstellung ganz hinten (`-3,35 cm`): `43,29 cm` von max. `47,72 cm` (`4,43 cm` Reserve).
- **Konstruktive Sicherung im Neubau v2:**
  1. `Grip_R`, `Foregrip_L` und `Stock` bleiben auf den Millimeter identisch.
  2. Der Pistolengriff behält die bewährte Querschnitts- und Neigungsgeometrie um `(0, 0, 0)` (`X ∈ [-7,3; +0,7]`, `Z ∈ [-11,2; +1,35]`, Breite `~3,3–3,8 cm`), der Abzugsbügel bietet großzügigen Handschuh-Freiraum um das Züngel (`X ∈ [0,2; 7,2]`, `Z ∈ [-3,6; +0,9]`).
  3. Die Unter-/Außenkontur des Pump-Vorderschafts liegt bei `Foregrip_L = (26,25; -2,44; -2,02)` (Blender) **und durchgehend bis zu 10 cm weiter hinten (`X = 16,25 cm`, Ergänzung Main „Dritte Runde“ / `technik/auftrag-zielhaltung.md`)** exakt bündig an (`0,0 cm` Luft/Eindringung), bleibt seitlich innerhalb `|Y| ≤ 4,18 cm` und bietet eine **20,2 cm lange durchgängige Greifzone** (`X = 15,40..35,60 cm`).
  4. Die hintere Kante des verlängerten Vorderschafts beginnt in Ruhe bei `X = 15,40 cm` (`0,85 cm` hinter dem `-10 cm`-Greifpunkt `X = 16,25 cm`) und fährt beim vollen Pumpweg (`-3,35 cm`) auf `X = 12,05 cm` zurück. Der untere Systemkasten-Absatz (`X ≤ 11,95 cm`), die vordere Unterkante der Schutzbleche (`X ≤ 11,92 cm`), die bündige Ladeklappen-Lippe (`X ≤ 11,92 cm`) und der Kassetten-Schuh (`X ≤ 11,72 cm`) sind gezielt zurückgenommen. Damit bleiben am Umkehrpunkt **0,33 cm klarer Abstand** zur Magazinkassette (`X ≤ 11,72 cm`), **0,10 cm** zum unteren Systemkasten (`X ≤ 11,95 cm`) und **4,15 cm** zum Abzugsbügel (`X ≤ 7,90 cm`). Die doppelten Repetierschienen (`Y = ±3,18 cm`, außerhalb der Kassette `|Y| ≤ 2,84 cm`) gleiten in eigenen gefrästen Führungsnuten sauber ins Gehäuse ein.
  5. **Ehrliche Greifgrenze beim gleichzeitigen Repetieren mit `-10 cm` Handversatz:** Im Anschlag trägt der verlängerte Vorderschaft (`X = 15,40..35,60 cm`) die linke Hand auch voll um `-10 cm` nach hinten versetzt (`X = 16,25 cm`) sauber vor Magazinschacht (`X ≤ 11,92 cm`) und Abzugsbügel (`X ≤ 7,90 cm`). Führt dieselbe um volle `-10 cm` nach hinten geschobene Handfläche (~8–9 cm Handschuhbreite) zusätzlich den kompletten Pumpweg von `-3,35 cm` mit (`X_Mitte = 12,90 cm`), reicht der hintere Handballen der Handschuh-Geometrie bis ca. `X = 8,65 cm` in den Bereich des Kassetten-Schuhs (`X = 8,28..11,72 cm`, `Z = -2,66..-1,35 cm`). Da `magazine`-Knochen (`X = 10,04 cm`) und `MagTarget` unverändert bleiben, ist die reine Waffengeometrie über alle 25 Pumpstellungen kollisionsfrei; für breite Panzerhandschuhe bleibt beim Repetieren ein Versatz bis ca. `-6,5 cm` ohne Kassetten-Kontakt (statisch im Anschlag voll bis `-10,0 cm`). Die finale Handschuh-Prüfung erfolgt mit der neuen C++-Zielhaltung.

## 3. Übertragung der Fotostudie in den Aufbauplan (v2)

Aus den 26 gesichteten Originalfotos ergeben sich sechs gezielte Verbesserungen gegenüber dem alten Kastenmodell (`arsenal.py` / `schrotflinte.webp`):

1. **Systemkasten statt Leder-/Messingblock:** Zweischichtiger Aufbau aus dunklem parkerisiertem Stahlgrundkörper und aufgeschraubten, klar gefasten **matten hellen Schutzblechen** (im Farb- und Kantenstil von Spare A01 und Sturmgewehr), sauber abgesetzte obere Picatinny-Schiene, **echte vertiefte Auswurffenster-Tasche** rechts (`Eject`) mit darin sichtbarem bewegtem blankem Verschlussblock (`bolt`), versenkte Querstifte und definierte Siegel-Auflage links (`Seal`).
2. **Zwillingslauf mit gelochtem Hitzeschild & Laufbrücke:** Zwei klar getrennte dickwandige Stahlläufe (`Y = ±2,44 cm`, `Z = 5,88 cm`, Außenradius `2,08 cm`, echte Mündungsbohrungen), überspannt von einem **gelochten Hitzeschild** mit sichtbarem Luftspalt über den Läufen, plus eine verschraubte vordere Lauf-/Führungsrohr-Klemmbrücke.
3. **Gezahnte Breacher-Mündungsaufsätze (`bells`):** Abnehmbare Zwillings-Abstandsmündungen (`X = 42,0..51,0 cm`) mit gezahnter Breacher-Krone, gefrästen radialen Gasports, Hitzering und tief gebohrter Mündung — funktional passend zum Spielnamen „Door Opener“.
4. **Pump-Vorderschaft, Repetierschienen & Ladeöffnung:** Ergonomisch abgerundeter, tief geriffelter Polymer-Vorderschaft (`X = 15,40..35,60 cm`, 20,2 cm lange Greifzone inkl. `-10 cm`-Versatz bis `X = 16,25 cm`) mit 10 Querrillen und integrierten gefasten Handstopp-Lippen, der auf dem zentralen unteren Stahlrohr (`Z = 1,27 cm`) läuft; **zwei sichtbare blanke Stahl-Repetierschienen** (Action Bars, `Y = ±3,18 cm`, außerhalb der Kassette) verbinden ihn mechanisch mit dem Systemkasten; unten am Magazinschacht (`MagTarget`) sitzen gefaste Schachtwände, eine bündige **Ladeklappen-Führungslippe** (`X ≤ 11,92 cm`) und der griffige Schuh der 6-Schuss-Kassette.
5. **Kolben, Gummischaftkappe & Reservepatronen (`stock` + `loops`):** Verstärkter taktischer Polymer-Kolben mit angedeuteter Wangenauflage (statt flachem Lederbrett), abgesetzter **belüfteter Gummischaftkappe** (horizontale Kompressionsschlitze, 2 versenkte Befestigungsschrauben, Trennfuge zum Kolben) und einer sauber verschraubten seitlichen Halterung für 5 realistische 12-Gauge-Patronen (gerippte matte rote Hülse, kurze Messingkappe mit Rand).
6. **Geschützte Visierung (`sight`):** Geschütztes Ringvisier (Ghost Ring mit seitlichen Schutzohren) hinten auf der Schiene und massives geschütztes Korn vorn auf dem Mündungssteg.

## 4. Werkstoff- und Abnutzungsplan (für Hochmodell & Texturphase)

Alle sechs Hauptwerkstoffe erhalten eigene PBR-Karten (keine geteilten Kacheln mit bloßer Umfärbung; Detailstruktur später über gemeinsame kachelnde Detailkarten im Waffenbudget, Grundkarten 2048/4096 nach Freigabe und Packmessung):

| Werkstoffplatz | Bauteile | Albedo / Charakter | Rauheit | Metall | Gezielte Abnutzung (nur mit Grund) |
| --- | --- | --- | --- | --- | --- |
| `M_Schleuse_SteelDark` | Systemkasten-Kern, Zwillingsläufe, Hitzeschild, Führungsrohr, Abzugsbügel, Schiene, Breacher-Kronen | Matt-dunkelgrauer parkerisierter Waffenstahl (kein Spiegelglanz) | 0,44–0,58 | 0,88 | Schmale blanke Kanten am Auswurffenster, an der gefasten Ladeöffnung, an der Schiene und den Breacher-Zähnen; Ruß/Hitzezone an den Gasports |
| `M_Schleuse_SteelRaw` | Verschlussblock, doppelte Repetierschienen, Ladeklappe, Führungsrohr-Laufbahn, Stifte | Helle, kühl gebürstete Funktionsflächen | 0,20–0,34 | 0,95 | Starke gerichtete Längskratzer in Repetierrichtung + dunkle Öl- und Schmutzfilme in den Führungsnuten |
| `M_Schleuse_PlateIvory` | Aufgeschraubte seitliche Systemkasten-Schutzbleche, schmale obere Hitzeschild-Wangen (Spare-/Sturmgewehr-Stil) | Mattes warmes Elfenbein/Sandgrau (Keramik/Decklack, Nichtmetall!) | 0,58–0,72 | 0,00 | Abplatzungen bis zur dunklen Grundierung/Stahl nur an äußeren Fasen, Schraubensitzen und Handschuh-Reibstellen |
| `M_Schleuse_Polymer` | Pump-Vorderschaft, Pistolengriff-Kern, Kolbenkörper, Kassetten-Schuh, Patronenschlaufen-Träger | Tiefmattes faserverstärktes Anthrazit-Polymer | 0,62–0,78 | 0,00 | Leicht glatter polierte Rippenrücken am Pumpgriff und Pistolengriff durch Handschuhkontakt; Staub in den Rillen |
| `M_Schleuse_Rubber` | Belüftete Gummischaftkappe am Kolben, Griff-Einlagen | Sehr stumpfes Tiefschwarz-Gummi | 0,78–0,88 | 0,00 | Leichter Abrieb an den äußeren Ecken der Schaftkappe, Staub in den Kompressionsschlitzen; kein Metallglanz |
| `M_Schleuse_Brass` | Patronenböden (5 Reserve + Kassetten-Sichtfenster), Charm-Öse, ausgewählte Sicherungs-/Laufstifte | Gedämpftes, leicht angelaufenes Messing (kein Spielzeug-Gold) | 0,30–0,44 | 0,94 | Leicht hellere Kanten an den Patronenrändern, dunkle Patina in Rillen |
| `M_Schleuse_ShellRed` | 5 Reservepatronenhülsen + rote Kassetten-Indikatoren | Mattes gedecktes Signalrot (geripptes Hülsen-Polymer, passend zu Spare-Akzenten) | 0,48–0,58 | 0,00 | Feine Schürfspuren durch Einschieben in die Schlaufen |
| `M_Ammo_Schleuse` | Seitliches Munitionsdisplay (tief gefasst hinter dunklem Schutzglas) | Emissiver Balken (`Fill`), eingefasst in dunkles Glas mit feinem Reflex | 0,08 (Glas) | 0,00 | Staub in der vertieften Rahmenfase |

## 5. Prüfkriterien für das Blockmodell (Phase 1)

1. Vollständige Proportions- und Baugruppen-Lesbarkeit im reinen Graubild (ohne Normalenkarten, ohne Texturen).
2. Nachweisbarer, kollisionsfreier Repetierweg (`bolt`: `0,0 cm` bis `-3,35 cm`, geprüft über 25 Stellungen) ohne Schnitt mit Systemkasten, Magazinkassette, Abzugsbügel oder Zwillingsläufen.
3. Alle 13 Sockets sitzen flächenbündig bzw. funktional exakt auf ihren Zielgeometrien; alle Außenmaße liegen innerhalb `pickup_collision`.
4. Prüfbilder in voller Auflösung (1920 × 1080): Gesamt schräg, Seite (links & rechts), 50 cm Detail am Systemkasten / Auswurffenster / Ladeöffnung / Pumpführung, Pumpstellung ganz hinten, sowie Gitternetz-Ansicht.
