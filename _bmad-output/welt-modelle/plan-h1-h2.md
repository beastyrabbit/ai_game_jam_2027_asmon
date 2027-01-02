# Ausbauplan H1 & H2 · Wiederverwendung des Baukastens & Größenrechnung

Kurzübersicht für den nächsten Schritt direkt nach der Werkstatt-Raumabnahme: Übertragung des freigegebenen Baukastens (`bodenriss08`, `putz04`, `schraubendreher02`, `kleinteile02`, Werkbank/Stahl/Holz) auf die Starträume von **H1 (Soft Landing)** und **H2 (Untere Ebene → später Outpost)**.

*(BC7/BC5 + Mips geschätzt auf Basis unserer gemessenen 2K- und 1K-Kartensätze: 1 kompletter 2K-PBR-Satz `C/DX/ACTR` ≈ **7,8–8,4 MB** in Unreal BC7/BC5 + Mips; 1 kompletter 1K-Satz ≈ **2,0–2,2 MB**; 512er Detailkarte ≈ **0,55 MB**; FBX-Modul ≈ **0,15–0,55 MB**.)*

## Gemeinsame Baukasten-Karten (einmal zahlen, in allen H1/H2-Räumen nutzen)

| Baukasten-Material / Kartensatz | Auflösung | Geschätzte Größe (BC + Mips) | Einsatz in H1 & H2 |
| --- | --- | --- | --- |
| Orisune-Bodenplatten & Riss (`bodenriss08` + `StoneMicro`) | 2K + 512 | ~8,4 MB | Landedeck-Steinring, Räume 1–6 |
| Orisune-Putz & 3D-Mauerwerk (`putz04` + `PlasterSand`) | 2K + 512 | ~8,5 MB | Alle Wände, Bögen & Brüche in Räumen 1–6 (über verschiedene Loch-Varianten auf derselben Karte!) |
| Militär-Stahl, Rost, Schweißnaht & Panzerblech (`werkstatt`) | 2K + 512 | ~8,2 MB | Kapsel-Zufahrt, Nordtor, Waffenschrank, Werkbank, Leitungen, Flicken |
| Verwittertes Holz & Stoff/Planen (`werkstatt`) | 1K + 1K | ~4,2 MB | Werkbank, Kisten, Lager, Quartier-Wäscheleinen & Pritschen |
| Kleinteile-Atlas (`Schraubendreher`, `NotesStencil`, Wachs/Messing) | 2 × 1K | ~4,1 MB | Werkstatt (Raum 2), Schrein (Raum 4), Quartier-Gesuchewand (Raum 6) |
| **Summe gemeinsame Baukasten-Basis** | — | **~33,4 MB** | **Trägt alle 7 Bereiche ohne Karten-Duplikate** |

## Räume von H1 & H2: Wiederverwendung, neue Teile & Zusatzkosten

| Abschnitt / Raum | Wiederverwendete Baukasten-Teile | Zusätzliche eigene Teile / Varianten | Zusatzgröße (Geometrie + eigene Karten) | Einsparung ggü. eigener Raum-Texturierung (~10 MB/Raum) |
| --- | --- | --- | --- | --- |
| **H1 · Landedeck & Zufahrt (Soft Landing)** | Bodenplatten (`bodenriss08`), Stahl/Flicken, Kabel, Nordtor-Mauer (`putz04`) | Kapsel + Luke (1 eigener 2K-Stahlsatz oder geteilter 1K-Zusatz), Einschlagspuren-Variante | ~4,8 MB (1K Kapsel-Decal/Detail + 1,8 MB Meshes) | ~5,2 MB |
| **H2 · Raum 1: Eingangshalle (später Torhalle)** | Bodenplatten + 2 neue `putz04`-Wandbruch-Varianten, Orisune-Bögen, Pflanzen aus `jam/pflanzen` | Deckenbruch-Modul (nutzt dieselbe `putz04`-Karte!) | ~1,4 MB (nur Geometrie-Varianten) | ~8,6 MB |
| **H2 · Raum 2: Raum mit Licht (später Werkstatt)** | Boden, Putz (2 Varianten), Werkbank, Schraubendreher, Kabel, Flicken | Frei stehender Lampensockel (nutzt `bodenriss08` + Stahl) | ~1,6 MB (Werkbank-FBX + Sockel) | ~8,4 MB |
| **H2 · Raum 3: Enger Gang (später Lager)** | Putz-Wände (1 kleine Bruch-Variante), Boden, Stahlkisten, Kabel, Ranken | Alter Cult-Waffenschrank (nutzt Militär-Stahl + 512er Beschriftung) | ~1,5 MB | ~8,5 MB |
| **H2 · Raum 4: Innenhof (später Hof + Schrein)** | Boden (mehrere Riss-Drehungen), Putz-Galerie, Kerzenschrein, Wachs/Siegel/Gesuche, Pflanzen | Galerie-Geländer + geschwungene Treppe (nutzen Orisune-Stein/Putz) | ~2,4 MB (Geometrie + Schrein-Varianten) | ~7,6 MB |
| **H2 · Raum 5: Halle des Porters** | Orisune-Boden, 4 dicke Säulen auf `putz04`-Karte (eigene Bruch-Variante), schweres Tor auf Militär-Stahl | 1 zusätzliche 1K-Bodenring-/Abnutzungskarte für den runden Kampfboden | ~3,2 MB | ~6,8 MB |
| **H2 · Raum 6: Letzte Tür / Quartier** | Putz, Boden, Holz/Stoff-Karten, Gesuche/Siegel (`NotesStencil`, mehrfach kombiniert), Kerzen | 1 zusätzliche 1K-Textil/Wäscheleinen- & Zettel-Variante | ~2,9 MB | ~7,1 MB |
| **Gesamt H1 + H2 (7 Bereiche)** | **Gemeinsame Basis: ~33,4 MB** | **Raumspezifische Zusätze: ~17,8 MB** | **~51,2 MB gesamt** | **~52,2 MB gespart** *(gegenüber ~103 MB bei eigenen Raumkarten; lässt ~38,8 MB Luft im 90-MB-Richtwert für Nest + Außenanlagen)* |

## Fazit für die Größenplanung

Durch die strikte Wiederverwendung derselben fünf geprüften Kartensätze (`bodenriss08`, `putz04`, Militär-Stahl, Holz/Stoff, Kleinteile) und reine **Geometrie-Varianten** (z. B. 3–4 unterschiedliche `putz04`-Lochformen auf exakt derselben 2K-Wandkarte) bleiben **alle sieben Startbereiche von H1 und H2 zusammen bei rund 51 MB** (BC + Mips) statt über 100 MB. Die exakte BC7/BC5-Nachmessung liefern wir direkt mit dem nächsten Schritt (Werkstatt als ganzer Raum).
