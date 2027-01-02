# Übergabe 3D-Welt · Post Relief

## Ziel und Grenze

Ein 6 × 6 m großes Muster für die Innenräume von Post Relief auf Clemency. Neun Soldaten des Cult of the First Engine halten seit elf Jahren aus. Sie halten ihre Geräte instand, weil Reparieren Glaubenspflicht ist. Auf der hellen, geschwungenen Architektur von Orisune sitzen nachträglich angeschraubte Leitungen und ein geschweißter Flicken. Die Werkbank PR 04 trägt einen Lagerring in Arbeit. Am Schrein bilden ein ausgedientes Lager und die beiden Marken mit der goldenen Reparaturnaht das Gegenstück.

Die Werkbank steht für diesen Vergleich neben dem Schrein. Im Spiel bleibt sie bei Bodkin in Raum 2, der Schrein in Raum 4. Keine Änderungen an Spielszene, Wegen, Deckung, Kollision, Questpunkten oder den bisherigen Weltexporten. Freigabe zur Übertragung auf andere Räume steht aus.

## Urteile im Wortlaut

- Spieler zum Material der früheren Innenräume „Der Boden ist extrem shiny. Kein Boden wäre so shiny.“
- Spieler zum Licht „Auch zum Beispiel irgendwelche Lampen, die irgendwo verbaut sind, sollten auch echtes Licht abgeben, damit es auch wirklich realistisch wird“
- Spieler zur Einordnung „sieht besser aus erinnerdich aber daran wir sind millität und wann und wo und wie unser unsiversum ist“
- Interne Prüfung von [Probe 1](werkstatt.md) „Aus 2 m wirkt es wie eine saubere Spielzeugwerkstatt.“ Die frühere positive Rückmeldung zu den Räumen war keine Abnahme dieses Musters.

- Interne Prüfung von [Probe 2](werkstatt-02.md) „Werkstatt 02 geht nach den ersten Originalen, Detailproben, Grau, neun Fotos und zwei Schiffsansichten zur Überarbeitung zurück.“ „Kalt/warm und freie Arbeitsmitte erhalten.“ Zum Bruch „Die Schollen am Putz wirken wie lose aufgesetzte Vielecke, die Fugen am Boden wie abgerundete weiche Kissen mit gleichartigen spitzen Steinen.“
- Interne Prüfung von [Probe 3](werkstatt-03.md) „Nicht bestanden, noch nicht dem User zeigen.“ Zu behalten: runder Guss und Lackschäden am Schraubstock, Schlüssel in `Schraeg`, Fall des Öltuchs, Flicken mit Schweißnaht, Aufbau und Lichtstimmung. Reihenfolge der Überarbeitung: 1. Bodenriss als 1 × 1 m Einzelprobe (eigene Bruchwand, aus Hochmodell gebacken), danach erst nach Freigabe Putz, Schraubendreher, Kerzen, kleine Rundteile/Schablonenschrift und elf Jahre Gebrauch.
- Interne Prüfung von Bodenriss 04 (lokale Vorstufe) „Oberfläche und Rissverlauf sind gut – ein klarer Fortschritt gegenüber Werkstatt 03!“ Zurück wegen drei Punkten: seilartige Wellen an der Bruchwand und kleine Durchblitz-Schlitze bei 2 m, schwarz glänzende Steinchen, glatte Rinne am Grund. Alle drei Punkte wurden in [Bodenriss-Probe (Stand 07)](bodenriss-01.md) behoben.
- Interne Prüfung von [Bodenriss Stand 07](bodenriss-01.md): Punkt 1 von der 3D-Leitung abgenommen; Gegenprüfung von Main mit klarer Bedingung vor Übernahme in den Baukasten: Blau-Stich komplett entfernen, Ursache klären, reines Albedo-Bild ohne Licht nachreichen, größere Plattenbruchstücke und mehr Krümel im Riss ergänzen, Außenkante des Prüfblocks klären. Umgesetzt und nachgewiesen in [Bodenriss Stand 08](bodenriss-02.md) (0 blaue Pixel in `Farbe-50cm`/`Farbe-2m`, Albedo ohne Licht beigelegt).
- Endgültige Freigabe für [Bodenriss Stand 08](bodenriss-02.md) durch 3D-Leitung und Main für den Baukasten. Drei verbindliche Vorgaben übernommen: (1) beim späteren Werkstatteinbau warmen Plattenstaub über die gemeinsame Detailkarte mit über das Rissbett legen, (2) ein festes gemeinsames Prüflicht für alle Weltteile ([prueflicht.py](../../art-source/world/werkstatt/prueflicht.py)) plus reines Albedo-Bild ohne Licht, (3) Putz direkt neben dem freigegebenen Boden im selben Bild zeigen.
- Prüfung von [Putz Stand 03](putz-01.md): von der 3D-Leitung abgenommen; Gegenprüfung von Main mit vier gezielten Korrekturen für den Baukasten (echte 3D-Steine im Mauerwerkskern statt gemalter Fugen, organische Schollen-Bruchkante mit parallelem Ablöseriss statt Ausstechform, unregelmäßige Haarrisse plus durchgehender Wandriss statt Stern, rechtwinkliges Fugenkreuz weglassen). Umgesetzt in [Putz Stand 04](putz-02.md) und von Main endgültig für den Baukasten freigegeben (Hinweise für Zusammenbau: Schutt/Staub über die Bruchkante, mehrere Lochformen aus demselben Aufbau).

## Versuche und Sicherungen

1. Probe 1 mit acht Kartensätzen, gerader Werkzeugreihe und vereinfachtem Wachs. 32,37 MB im Packtest. Die erste Fassung der Skripte und ihre Prüfbilder bleiben im Verlauf erhalten.
2. [Probe 2](werkstatt-02.md) mit neuem Werkzeug, Guss, abgelöstem Putz, einer flachen Schweißraupe, simulierter Stoffbahn, Schmelzrand, Ruß und zwölf Gesuchen. Beim Tuch sprang der Ölfleck an der Tischkante. Die zweite Abwicklung folgt den gemessenen Stofflängen und hält den Fleck beim Falten zusammen. Die Stahlkante liegt jetzt vor den Bohlen.
3. [Probe 3](werkstatt-03.md) mit glatteren Gussprofilen, getrennten Fräsflächen, vier Schraubendreherspitzen, anders geführtem Tuch und Naht, Gesuchen in drei Schriftbildern, gefügter Marke, stufenlosem Flammenverlauf und einem schrägen Blick. Bruch und Körner entstehen im Höhenfeld. Die Bodenleisten enden am Bruch.
4. Die drei Stände haben getrennte lokale Arbeitsverzeichnisse. Pro Stand liegen in `hoch` die Blender-Datei, Höhenfelder und zurückgelesenen Netze, in `spiel` die drei FBX, Karten und Zuordnungen. Dazu kommen die PNG-Originale unter `bilder` und das lokale Testarchiv. Probe 2 und 3 nutzen die unveränderten [CC0-Quellen](ki-und-assets.md#werkstatt-im-innenhof--einzelprobe) der ersten. Nur die geprüften Ansichten, Messwerte, Skripte und Berichte gehen ins Projekt.

## Nachbau und Prüfstand

[Python-Skripte](../../art-source/world/werkstatt/) für Blender 5.3.1. In einem neuen lokalen Arbeitsverzeichnis zuerst `quellen.py` mit dessen Unterordner `scans` aufrufen. Danach `maps.py` mit dem Arbeitsverzeichnis ausführen. Für `drape.py` in Blender das Verzeichnis nach dem Doppelstrich angeben. 60 Bilder mit Selbstkollision ergeben `hoch/Drape.npy`. Schwere Blender-Läufe nutzen die gemeinsame Sperre, niedrige Priorität und höchstens die Hälfte der Kerne.

- `scene.py` bekommt nach dem Doppelstrich das Verzeichnis und einen Modus. `hoch` sichert die graue Form, `export` baut und prüft die drei Spielstufen. `Grau`, `Draht`, `Farbe` und `Kontrolle` bekommen zusätzlich die Kameranamen aus dem [Bildvergleich](werkstatt-03.md). `test` überschreibt die entsprechenden Bilder mit kleinen Vorschauen.
- `bench.py` baut die 2,654 m breite, 1,06 m hohe Werkbank, `court.py` den Hof mit 6 m Wandhöhe und `votive.py` den Schrein. `letters.py` schreibt die Gesuche. `forge.py` behandelt Form und Oberflächenkoordinaten, `finish.py` die Werkstoffe.
- `transfer.py` prüft nach erneutem Einlesen die sieben Teile pro Stufe, Zentimetermaß, Dreiecke, Materialplätze und Flächen der Texturkoordinaten. `verify.py` und `measure.py` bekommen das Verzeichnis. Sie prüfen Karten, Lampensitz und Größe. [Messwerte](messwerte-werkstatt-03.json)
- Spielerhöhe der Kamera 1,66 m. Kontrollbild bei gleichem Tageslicht ohne die 16 Punktlichter und das Arbeitslicht. Fünf der 21 Kerzen sind erloschen.

- `pictures.py` bekommt Arbeitsverzeichnis, Ausgabeordner und den Namensteil `hoch-probe3`. Es prüft die volle Bildgröße, misst das Licht und erzeugt die WebP-Fassungen. Die aktuellen Python-Dateien sind je Stand lokal in `rebake` gesichert.
- `outside.py` aus dem Projektstamm liest die vorhandenen Außenmodelle und die Messwerte der drei Proben. [Größenbericht](weltgroesse.md)

## Offene Punkte und Entscheidung

- **Punkt 1 ([Bodenriss Stand 08](bodenriss-02.md)):** Endgültig für den Baukasten freigegeben (Staubbett beim Werkstatteinbau über die Detailkarte an den Plattenstaub angleichen).
- **Punkt 1 ([Bodenriss Stand 08](bodenriss-02.md)) & Punkt 2 ([Putz Stand 04](putz-02.md)):** Beide von 3D-Leitung und Main endgültig für den Baukasten freigegeben.
- **Punkte 3–5 ([Werkstatt-Kleinteile](kleinteile-01.md)):** Schraubendreher (4 Stück, 5.376 Dreiecke, 132 KB FBX, 1K-Kartensatz) sowie Kerzen, organische Wachssiegel, gefaste Bolzen, dickes Faserpapier und Militär-Schablone `PR 04` (8.070 Dreiecke, 193 KB FBX, 1K-Karte) liegen der 3D-Leitung zur kurzen Prüfung vor.
- **Direkt danach (nächster Schritt):** Zusammenbau des ganzen Werkstattraums mit allen freigegebenen Teilen + elf Jahren Gebrauch (Pflichtbilder: Eingang, Augenhöhe an der Bank, 50 cm, reines Albedo, Lichtkontrolle, reale BC+Mips-Größenmessung), gefolgt von Übertragung auf die Starträume H1 und H2.

Die Gesamtrechnung mit 124,75 MB ([weltgroesse.md](weltgroesse.md)) ist von der 3D-Leitung übernommen; die Sparliste erstellt sie zentral. Erst nach Freigabe der überarbeiteten Werkstatt-Einzelprobe und ausdrücklicher Zustimmung des Spielers wird auf weitere Räume übertragen.
