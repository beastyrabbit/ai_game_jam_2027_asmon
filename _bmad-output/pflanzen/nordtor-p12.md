# Nordzufahrt · Nacharbeit Punkt 1 und 2 (Einzelvergleich gegen Stand 04 · Endfassung)

Nach der Sichtprüfung von Nordzufahrt 04 und zwei gezielten Korrekturrunden mit 3D-Leitung und Projektleitung wurden Punkt 1 (**Großblattpflanze `Faltsegel`**) und Punkt 2 (**Stützwurzelbaum `Stelzast`**) an je einem Einzelobjekt fertiggestellt. Stand 04 bleibt als unveränderter Vergleich lokal gesichert. Alle 15 Vergleichsblätter zeigen links die unveränderte Fassung 04 und rechts die finale Fassung bei identischer Kamera und Beleuchtung, jeweils in **Grau** (ohne Normalenkarte), **Tag** (neutrale Sonne wie `Tag` in Probe 04) und **Netz** (Drahtmodell).

## Punkt 1: Großblattpflanze (`Faltsegel`)

![Großblattpflanze 50 cm bei neutralem Tageslicht, Stand 04 vs. Neu](bilder/Nordtor-P12-Faltsegel_50cm_Tag.webp)

- **50 cm:** [Grau](bilder/Nordtor-P12-Faltsegel_50cm_Grau.webp) · [Tag](bilder/Nordtor-P12-Faltsegel_50cm_Tag.webp) · [Netz](bilder/Nordtor-P12-Faltsegel_50cm_Netz.webp)
- **2 m:** [Grau](bilder/Nordtor-P12-Faltsegel_2m_Grau.webp) · [Tag](bilder/Nordtor-P12-Faltsegel_2m_Tag.webp) · [Netz](bilder/Nordtor-P12-Faltsegel_2m_Netz.webp)

Die neue Fassung verbindet die unverwechselbare Art-Identität des `Faltsegels` mit sauberer Nahbereichs-Geometrie:

- **Plastische Segelfalten ohne Zickzack:** Sieben markante, fächerförmig-längsgerichtete Segelfalten (rund 4,2 cm reale 3D-Faltentiefe bei sechs Vertices pro Falte auf 42 Quersegmenten) prägen bereits das Graubild plastisch aus, ohne das alte Zickzack-Origami oder schwarze Spitzenschlitze.
- **Saubere Adern, Mittelrippe und Randdicke:** Symmetrisch um die kräftige 3D-Mittelrippe gespiegelte Dreiecksteilung, gebogene Seitenadern (7,5 Paare im überarbeiteten Quadranten 0 von `Atlas_*`, Q1–Q3 unverändert), geschlossene Doppelschale mit rund 3,8 mm echter Randdicke in B0 und nur schmaler, unregelmäßiger brauner Saum an der Außenkante.
- **Klare warme rotbraune Unterseite:** Die Unterseite (`Falte_Unten`) nutzt dieselbe `Atlas_*`-Karte (0 Byte Zusatztextur) mit einer warmen rotbraun-kupfrigen Farbabstimmung und leichtem rötlichem Durchlicht; aufgestellte und leicht gedrehte Segel zeigen Ober- und Unterseite aus 50 cm und 2 m gleichzeitig.
- **Tiefer Bodenansatz:** Statt eines grünen Klumpens sitzen gekrümmte, unten rinnig verbreiterte Blattscheiden tief im Boden (`z = -0,08 m`), umgeben von überlappenden welken Scheidenresten (`Streu`) und kleinen Erdschollen (`Erdhaut`).

## Punkt 2: Stützwurzeln und Äste (`Stelzast`)

![Astansatz 50 cm bei neutralem Tageslicht, Stand 04 vs. Neu](bilder/Nordtor-P12-Stelz_50cm_Ast_Tag.webp)

- **50 cm Astansatz:** [Grau](bilder/Nordtor-P12-Stelz_50cm_Ast_Grau.webp) · [Tag](bilder/Nordtor-P12-Stelz_50cm_Ast_Tag.webp) · [Netz](bilder/Nordtor-P12-Stelz_50cm_Ast_Netz.webp)
- **50 cm Wurzelansatz:** [Grau](bilder/Nordtor-P12-Stelz_50cm_Wurzel_Grau.webp) · [Tag](bilder/Nordtor-P12-Stelz_50cm_Wurzel_Tag.webp) · [Netz](bilder/Nordtor-P12-Stelz_50cm_Wurzel_Netz.webp)
- **2 m Stamm und Stützwurzeln:** [Grau](bilder/Nordtor-P12-Stelz_2m_Grau.webp) · [Tag](bilder/Nordtor-P12-Stelz_2m_Tag.webp) · [Netz](bilder/Nordtor-P12-Stelz_2m_Netz.webp)

- **Verschmolzene Oberfläche und straffe Astkragen:** Stamm, straffe Astkragen, Primäräste, Gabeläste und die im 2-m-Vergleich bestätigten, teils gegabelten Stützwurzeln (mit dezent aufgeweitetem Bodenkontakt) sind per OpenVDB-Voxel-Remesh (`17,5 mm`) und kontrollierter Glättung zu einer einzigen durchgehenden Oberfläche verschmolzen.
- **Scharfe Rindengrate und runder 50-cm-Umriss:** Anisotrop gefiltertes 3D-Höhenrelief aus dem CC0-Weidenrinden-Scan (`Bark Willow`) wird über Mehrsegment-Gewichtung aufgeprägt; das anschließende Dezimieren schützt über eine Vertex-Gruppe gezielt Rindengrate und den Nahbereich unter 6,8 m, sodass der Stamm-Umriss aus 50 cm rund und detailreich bleibt.
- **Wuchsrichtungs-treue UVs ohne Quermuster:** Alle Zwickel- und Satteldreiecke zwischen Stamm und Stützwurzeln werden streng entlang der lokalen Wuchsrichtung `T` (und quer dazu `cross(N, T)`) projiziert – das maximale UV-Verhältnis des gesamten Holzmodells liegt bei `7,50` ohne waagerechte Streifen im vorderen Wurzelzwickel.
- **Organisches Rindenritzen-Moos, Flechten und beblätterte Lianen:** Harte Polygon-Flicken wurden komplett entfernt. Stattdessen steuert ein weich berechnetes Vertex-Color-Attribut (`Col`, im FBX mitexportiert) in Verbindung mit der 2K-Rinden-AO (`T_Borke_ACTR.R`) absolut mattes Moos gezielt in den tiefen Rindenritzen und auf der Schattenseite sowie zarte salbeigrüne Krustenflechten auf trockeneren Rindenplatten – ohne harte Kanten und ohne Zusatztextur. Hängende Luftwurzeln tragen wieder kleine Blätter und sitzen so weit außen am Ast, dass kein Blatt quer vor dem Astkragen hängt.

## Vorlagen und gelesene Anleitungen

Vor dem Umbau wurden je Thema über 20 echte Fotoreferenzen auf Wikimedia Commons gesichtet ([Alocasia/Anthurium-Blätter und Blattadern](https://commons.wikimedia.org/w/index.php?search=Alocasia+OR+Anthurium+tropical+leaf+veins+midrib&title=Special:MediaSearch&type=image), [Pandanus-Stützwurzeln](https://commons.wikimedia.org/w/index.php?search=Pandanus+stilt+roots+OR+tree+branch+collar+bark&title=Special:MediaSearch&type=image), [Baum-Astkragen](https://commons.wikimedia.org/w/index.php?search=branch+collar+tree&title=Special:MediaSearch&type=image)) sowie die projektintern bestätigten Artbilder (`11-Segelstaude.webp`, `Bruchstelle-04-Wurzeln.webp`). Es wurden keine externen Fotos heruntergeladen oder als Textur übernommen.

- **Blattadern, 3D-Dicke und Kantenführung ([Polycount Foliage Wiki](https://wiki.polycount.com/wiki/Foliage), [Blender Solidify Manual](https://docs.blender.org/manual/en/latest/modeling/modifiers/generate/solidify.html)):** Flache Blattkarten ohne eigene Rückseiten-Geometrie und ohne ausgeformte Mittelrippe kippen im Nahbereich zu papierdünnen Kanten mit harten Normalensprüngen. Für das `Faltsegel` wurden deshalb Ober- und Unterseite samt abgerundetem Randstreifen als geschlossene Schale mit plastischen Segelfalten und 3D-Mittelrippe gebaut und die Quad-Diagonalen links und rechts symmetrisch ausgerichtet.
- **Verschmelzen von Ästen und Astkragen ([Blender Remesh Manual](https://docs.blender.org/manual/en/latest/modeling/modifiers/generate/remesh.html), [SpeedTree Branch Welding](https://docs9.speedtree.com/modeler/doku.php?id=branch_generator)):** Getrennte Ast- und Wurzelröhren lassen sich über ein geschlossenes Ausgangsvolumen per OpenVDB-Voxel-Remesh zu einer wasserdichten Haut verschmelzen, die danach gezielt geglättet und für das Spiel reduziert werden kann. Daraus wurde der Ablauf aus wulstig-straffen Ansätzen, Voxel-Remesh, anisotroper 3D-Rindenverschiebung aus dem CC0-Scan und rindengrat-gewichteter Dezimierung auf B0 bis B2 abgeleitet.

## Vergleich mit Fotos, Stand 04 und Helldivers 2 (Gacrux)

Im Vergleich zu den Dschungelplaneten aus Helldivers 2 (Gacrux) erreichen die Großblattpflanze und der Stützwurzelstamm aus 50 cm und 2 m nun organische Formtiefe, fremdartige Eigenständigkeit und glaubwürdige, matte Oberflächen ohne Plastikglanz, ohne Zickzack-Origami und ohne eingesetzte Rohre. Offen bleiben im Gesamtschnitt noch die bisher unberührten Punkte 3 bis 7 sowie die Übernahme des Vertex-Color-Rindenritzen-Blends in das Unreal-Mastermaterial.

| Bereich | Fotos / Maßstab | Stand 04 | Neu (Endfassung P1 & P2) | Offene Schwäche |
|---|---|---|---|---|
| Großblattpflanze (`Faltsegel`) | Markante Fächer-/Segelfalten, kräftige Mittelrippe, geschwungene Adern, warme rotbraune Unterseite, tiefer Bodenansatz. | Zickzack-Adern, Origami-Spitzen mit schwarzem Schlitz, orange gestreifte Stiele. | 7 plastische glatte Segelfalten (4,2 cm Tiefe), warme rotbraune Unterseite (`Falte_Unten`), geschlossene 3,8-mm-Randdicke, tiefer Bodenansatz mit Scheiden, Erde und welken Resten. | In B1/B2 aus Budgetgründen einseitige Schale (Unreal-Material nutzt `TwoSidedSign` für die rotbraune Rückseite). |
| Astansätze & Stamm-Umriss (`Stelzast`) | Straffe, muskulöse Astkragen, runder rissiger Stamm-Umriss, weiterlaufende matte Rinde. | Glatte Ast-Röhren mit harter Schnittlinie und kantiger Ecke unten. | Per Voxel-Remesh verschmolzene, straffe Astkragen, rindengrat-gewichtetes Dezimieren für runden 50-cm-Umriss und scharfe Rindenfurchen. | Feine Kronen-Endzweige und Blattbüschel sitzen weiterhin als eigene Geometrie auf den verschmolzenen Haupt- und Gabelästen. |
| Stützwurzeln & Bewuchs (`Stelzast`) | Gebündelte, teils gegabelte Stelzen, rissige Rinde, weiches Moos in Rindenritzen und Schattenseite, beblätterte Lianen. | Glatte Rohre mit Material- und Geometriebruch am Stamm, keine Rindenritzen-Moosmaske. | Bestätigte 2-m-Form mit dezent aufgeweitetem Bodenkontakt, wuchsrichtungs-treue UVs (max. `7,50`, null Quermuster), weiches Vertex-Color/AO-Rindenritzen-Moos & Flechten, saubere beblätterte Lianen. | Der Vertex-Color-Blend (`Col.R`/`Col.G` × `T_Borke_ACTR.R`) muss beim Einbau im Unreal-Material einmalig verdrahtet werden. |

## Maße, FBX-Rückimport und 120-MB-Budget

Alle sechs exportierten FBX-Dateien (`B0` bis `B2`) bestanden den Rückimport mit dem projektinternen [FBX-Prüfer](../../art-source/plants/breach_ue/readback.py) (Einheiten, Materialplätze, endliche Koordinaten, UV-Verzerrung ≤ 14,00):

- **`SM_Nord_Faltsegel`:** B0 `49.832` Dreiecke (`1.501.884 B`, max. UV-Verhältnis `14,00`), B1 `5.334` (`172.588 B`, `13,99`), B2 `1.448` (`62.396 B`, `10,64`). Höhe `-0,08` bis `1,54 m`.
- **`SM_Nord_Stelzast`:** B0 `85.040` Dreiecke (`3.414.652 B`, max. UV-Verhältnis `14,00`, Holz-Körper allein `7,50`), B1 `22.780` (`1.054.156 B`, `13,99`), B2 `6.328` (`334.556 B`, `14,00`). Höhe `-0,44` bis `14,33 m`.
- **Budget-Probe:** Beim Austausch von `Faltsegel`, `Stelzast` und dem geänderten `Atlas`-Quadranten im lokalen Testarchiv steigt die gepackte Größe von `111.312.210 B` (`111,31 MB`) auf **`112.945.391 B` (`112,95 MB`)** (+1,63 MB) und bleibt **7,05 MB unter der 120-MB-Grenze**.

Die großen Quelldateien, Original-PNGs in voller Größe und FBX-Proben liegen lokal in der getrennten Sicherung der Einzelprobe; `Nordtor04` und `art-source/export/plants/nord/` wurden vor dem abschließenden Urteil nicht überschrieben.
