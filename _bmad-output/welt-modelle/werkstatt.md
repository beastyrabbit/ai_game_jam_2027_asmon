# Reparaturplatz in Raum 4

[Dritte Probe mit Einzelvergleich](werkstatt-03.md) · Diese Seite beschreibt den ersten Stand.

Einzelprobe für Post Relief auf Clemency. Die neun Soldaten halten die Stellung seit elf Jahren. Im Cult of the First Engine gehört das Instandsetzen zum Glauben. In die hellen, geschwungenen Rippen von Orisune hat die Truppe ihre Versorgungsleitungen und die Werkbank mit der Kennung PR 04 eingebaut. Die ausgebesserte Platte, der eingespannte Lagerring und die zwei Marken am Schrein erzählen dieselbe Geschichte.

## Fotostudie vor dem Bau

Pro Thema mindestens 20 echte Aufnahmen auf Wikimedia Commons angesehen, Zeichnungen aus den gemischten Reihen ausgenommen. Nur Sichtung, keine Kopien. Die folgenden Links führen zu den Motivgruppen.

- [Mauer](https://commons.wikimedia.org/wiki/Category:Stone_walls), [Abplatzungen](https://commons.wikimedia.org/wiki/Category:Spalling) und [Pflaster](https://commons.wikimedia.org/wiki/Category:Stone_pavements). Die Kanten brechen unregelmäßig aus. Der Bruch weitet sich stellenweise, Innenflächen bleiben rau. Tritte glätten die Plattenmitte. Feuchte sitzt länger an den Rändern.
- [Schweißstellen](https://commons.wikimedia.org/wiki/Category:Welds) und [Kabel](https://commons.wikimedia.org/wiki/Category:Electric_cables). Raupen bestehen aus überlappenden Schuppen an der Verbindung. Schellen halten Bündel, dazwischen hängt die Leitung durch. Vor einem Anschluss bleibt Biegeradius.
- [Werkbänke](https://commons.wikimedia.org/wiki/Category:Workbenches) und [Schraubstöcke](https://commons.wikimedia.org/wiki/Category:Vises). Leere Arbeitsmitte, Abrieb an der Vorderkante, Schraubstock am Rand mit Platz für den durchrutschenden Knebel. Schwere gerundete Gussteile, austauschbare Backen und blanke Spindel.
- [Schlüssel](https://commons.wikimedia.org/wiki/Category:Combination_wrenches), [Hammer](https://commons.wikimedia.org/wiki/Category:Claw_hammers) und [Ölkannen](https://commons.wikimedia.org/wiki/Category:Oilcans). Versetztes Maul, flacher Steg und starker Ring. Ovaler Stiel, abgesetzte Schlagfläche. Dünne Tülle, um gezielt an ein Lager zu kommen.
- [Späne](https://commons.wikimedia.org/wiki/Category:Metal_swarf) und [Lappen](https://commons.wikimedia.org/wiki/Category:Rags). Kurze gedrehte Bänder unter der Bearbeitungsstelle. Die freie Ecke des Tuchs zieht die Falten über den Rand.
- [Kerzen](https://commons.wikimedia.org/wiki/Category:Votive_candles), [Opfergestelle](https://commons.wikimedia.org/wiki/Category:Votive_candle_racks) und [Zettel](https://commons.wikimedia.org/wiki/Category:Sticky_notes). Stummel zwischen neuen Kerzen, erkaltete Tropfen am Rand der Schale, Ruß oberhalb der Flamme. Eine befestigte Ecke lässt das Papier unten abstehen.

## Umfang und Nachbau

Der Versuchsaufbau rückt Werkbank und Schrein für den Vergleich zusammen. Die Werkstatt von Bodkin bleibt laut Raumplan in Raum 2, der Schrein in Raum 4. Keine Änderung an der Spielszene, an Kollision, Deckung, Questpunkten oder Wegen. Die Lampen und die Darstellung der Marken sind ein Gestaltungsvorschlag für diese Probe.

[Quellordner](../../art-source/world/werkstatt/) mit getrenntem lokalem Arbeitsverzeichnis außerhalb des Repositorys. Python mit NumPy, Pillow, OpenCV und requests, dazu Blender 5.3.1. Alle Aufrufe mit niedriger Priorität und höchstens halber Kernzahl. Render teilen sich die vereinbarte Sperre.

1. `quellen.py` bekommt den Unterordner `scans` als Argument. Es prüft die lizenzierten Originale gegen die Prüfsummen von Poly Haven. [Quellen und KI](ki-und-assets.md#werkstatt-im-innenhof--einzelprobe)
2. `maps.py` bekommt das Arbeitsverzeichnis. Es erzeugt die Höhenfelder in `hoch` und die Karten in `spiel`. Bei Stein bilden je 4096 × 4096 Höhenproben das Relief mit Fugen und Ausbrüchen. Die Dreiecksnetze für das Hochmodell und die drei Spielstufen tasten dasselbe Feld ab. Die kleinen Formen entstehen aus denselben Querschnitten mit weniger Zwischenstufen.
3. Blender im Hintergrund mit `scene.py`. Nach dem Doppelstrich folgen das Arbeitsverzeichnis und der Modus. `hoch` sichert die graue Form als PostRelief.blend. `export` erzeugt drei FBX und liest jede Datei in eine leere Szene zurück. Jede zugehörige JSON benennt Teile, Materialplätze, Parameter, Karten und Lichtpositionen. Für die Aufnahmen folgen auf `Grau`, `Draht` oder `Farbe` die gewünschten Kameranamen. Die Aufnahmen zeigen die generierte Nahstufe in Cycles.
4. `measure.py` bekommt das Arbeitsverzeichnis. Es misst eine lokale Größenprobe mit allen drei wieder eingelesenen Detailstufen.

Farbe ist sRGB. Die Normalenkarte ist linear mit DirectX-Grün, für Blender umgekehrt. Die linearen ACTR-Kanäle beschreiben örtliche Abschattung aus Höhenunterschieden, Krümmung, relative Reliefdicke und Rauheit. Die ersten drei sind aus dem Höhenfeld geschätzt. Absolute Wandstärken und Schatten zwischen getrennten Bauteilen sind darin nicht enthalten. Cycles berechnet die Schatten im Bild. Die kleineren Metallteile teilen sich die Feinstruktur mit eigenen Werten pro Werkstoff. Jedes sichtbare Feuer hat einen eigenen Lichtpunkt. Die Arbeitsleuchte strahlt über eine längliche Fläche nach unten. Der offene Hof erhält Waldlicht und Sonne.

## Bilder der Nahstufe

[Gesamter Aufbau](pruefbilder/hoch-probe-Ganz.webp) · [Augenhöhe 1,66 m](pruefbilder/hoch-probe-Auge.webp) · [Graubild](pruefbilder/hoch-probe-Grau.webp) · [Dreiecksnetz](pruefbilder/hoch-probe-Draht.webp)

| Motiv | Bisher | Muster aus rund 2 m | Einzelheit aus rund 50 cm |
|---|---|---|---|
| Werkbank | ![Alte Bank](pruefbilder/hoch-bench.webp) | ![Bank](pruefbilder/hoch-probe-Bank.webp) | ![Eingespannter Lagerring](pruefbilder/hoch-probe-Lager.webp) |
| Schrein | ![Alter Schrein](pruefbilder/nah-schrein.webp) | ![Schrein](pruefbilder/hoch-probe-Altar.webp) | ![Wachs](pruefbilder/hoch-probe-Kerzen.webp) |

[Stahlflicken mit Schweißnaht](pruefbilder/hoch-probe-Wand.webp) · [Ausgebrochener Boden](pruefbilder/hoch-probe-Boden.webp)

Die bisherigen Aufnahmen stammen aus dem damaligen Rundgang. Perspektive und Licht unterscheiden sich. Bei der Probe werfen einfache Seitenwände und die angedeutete Galerie Schatten. Sie gehören zum Lichtaufbau und fehlen in der freigestellten Übersicht. Für die Zettel dienen kurze Striche und Siegel als Stellvertreter für die Gesuche. Aus der Nähe bleiben einzelne Wachsformen und die steilsten Kanten im Pflaster kantig.

## Prüfung

Nach dem Export prüft `verify.py` mit dem Arbeitsverzeichnis als Argument die Formate und Auflösungen aller zugeordneten Karten und gleicht die Leuchten mit den zurückgelesenen Flächen ab. Das [Kontrollbild](pruefbilder/hoch-probe-Kontrolle.webp) im Modus `Kontrolle Auge` lässt Tageslicht, Belichtung und die leuchtenden Oberflächen unverändert. Nur die 17 zusätzlichen Leuchten sind ausgeschaltet. Bei den 21 Kerzen brennen 16. Die übrigen fünf haben nur einen Docht. In jeder Stufe muss jede Flamme genau einem Lichtpunkt zugeordnet sein. Die Leuchtfläche liegt rund 14 mm unter dem Glas. Die Lichtdaten stehen in der JSON und müssen in Unreal angelegt werden.

In den beiden PNG-Aufnahmen bei 1800 × 1012 Pixeln steigt die mittlere Bildhelligkeit an der Werkzeugwand von 38,9 auf 102,7 und an den Kerzen von 51,8 auf 67,5. Der Boden vorn verändert sich von 59,3 auf 60,9. Gemessen ist die sichtbare Wirkung im fertigen Bild, Einheit 0 bis 255. Gewichtung R/G/B mit 0,2126/0,7152/0,0722. Die Ausschnitte ab links oben in Pixeln sind X 250–859 und Y 340–494, X 1180–1579 und Y 531–667 sowie X 898–979 und Y 911–992.

## Größenprobe und Grenze

[Messwerte](messwerte-werkstatt.json) in Bytes, bei Paaren jeweils vor und nach Deflate. Die lokale Hochfassung hat **9.680.884 Dreiecke** und belegt 94.484.710 Bytes als Blender-Datei. Sie bleibt zusammen mit den Höhenfeldern, Originalkarten und Vergleichsexporten lokal gesichert.

| Spielstufe | Dreiecke | FBX in Bytes | Geometrie in der Packprobe in Bytes |
|---|---:|---:|---:|
| Nah | 376.548 | 10.288.684 | 1.386.193 |
| Mittel | 165.800 | 5.394.076 | 876.765 |
| Fern | 70.922 | 2.342.892 | 423.945 |

Alle sieben Teile in allen drei Stufen zurückgelesen. Die Fläche der UV-Dreiecke liegt nach Maßstabsabgleich zwischen 29,66 und 100,33 Prozent der räumlichen Dreiecksfläche. Die stärkste Schräge liegt an der Bruchkante. Kein flaches UV-Dreieck, kein Bildpfad im FBX. Die Nahstufe nutzt 29 benannte Werkstoffe auf acht Kartensätzen.

| Posten | Auflösung | Gepackt in MB |
|---|---:|---:|
| Boden und Wand | je 2048 | 19,69 |
| Bohlen, Stahl und Flicken | je 1024 | 7,81 |
| Gewebe, Lappen und gemeinsame Körnung | je 512 | 2,18 |
| Drei Geometriestufen, Zuordnung und Archivverwaltung | | 2,70 |

Die Spielquellen belegen 79.539.593 Bytes. Das **Testarchiv misst 32.372.265 Bytes**. BC1 für Farbe, BC5 für Normalen, BC3 für ACTR, mit allen Verkleinerungen bis 1 × 1. Für die Geometrie sind Positionen mit 16 Bit je Achse, UVs mit halber Genauigkeit, Differenzen der Indizes und ein Byte je Materialindex angesetzt. Die Messung setzt neu berechnete Normalen und Tangenten voraus. Die Bilder verwenden die PNG-Karten und die Nahstufe vor dieser Kompression.

### Was würde der Kern kosten?

Der [Raumplan](../spieldetails/raeume.md) enthält sechs Räume einschließlich Hof. Mit Schleuse, Schacht und Höhle rechne ich neun Bereiche. Pro Bereich ist ein eigener Satz Formen in Größe dieser Probe kalkuliert. Weitere Wandfelder, Stützen und Böden werden als Kopien platziert. Das setzt modulare Wiederverwendung auch in großen Räumen voraus.

| Annahme | Sechs Räume | Mit den drei Bereichen des Nests |
|---|---:|---:|
| Alle acht Kartensätze geteilt, je Bereich 2,70 MB neue Formen und Begleitdaten | 45,86 MB | 53,96 MB |
| Wie oben, je weiterem Bereich eigene Karten wie Flicken und Lappen für zusammen 3,27 MB | 62,20 MB | 80,10 MB |
| Alle acht Kartensätze je Bereich neu | 194,23 MB | 291,35 MB |

Für die zweite Rechnung bleiben **9,90 MB** bis zum Richtwert von 90 MB für die gesamte Welt. Ein zweiter Satz eigener Formen pro Bereich würde bereits weitere 24,28 MB kosten. Landedeck, zusätzliche Brutflächen, Außenkulisse und Laufzeitkosten sind hier noch offen. Für den Kern würde ich Stein, Holz und Stahl teilen, Brüche variieren und eigene Karten vor allem für nahe Reparaturen, Gesuche und Gerät vorsehen. Ob die gesamte Welt passt und wie viele Schattenlichter gleichzeitig möglich sind, lässt sich erst am gepackten Unreal-Spiel und im Bildratentest beurteilen.
