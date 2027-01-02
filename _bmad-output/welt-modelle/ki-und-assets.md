# KI und Assets der 3D-Welt

| Datum | Werkzeug | Wofür |
| --- | --- | --- |
| 2027-01-01 | Claude Code mit Claude Opus 5.6 | Grundriss, Python-Skripte, Prüfungen, Texte |
| 2027-01-01 | Blender 5.3.1 | Modelle bauen, prüfen, exportieren, Kontrollbilder |

Beim ersten Grundriss verwendete fremde Modelle, Oberflächen und Bilder: keine. Vorlagen sind die eigenen, mit KI erzeugten Bilder aus [concept-art-welt](../concept-art-welt/ki-und-assets.md).

Ab dem Aufzug am 1. Januar 2027 übernimmt OpenAI Codex (gpt-6.3-astra) die Arbeit. Aufzug, Fahrweg, Prüfungen und Dokumentation der grauen Räume. Keine neuen fremden Assets.

OpenAI Codex (gpt-6.3-astra) und Blender 5.3.1 für den Hochkultur-Baukasten, selbst berechnete Oberflächen, Hofaufbau, Prüfbilder und Export. Grundlage ist die eigene Architekturvorlage 03. Keine externen Modelle oder Texturen.

OpenAI Codex (gpt-6.3-astra) und Blender 5.3.1 für das graue Außengelände, die Weg- und Sichtprüfung und den Export nach der eigenen Kernkarte 8728ea6. Keine fremden Assets.

OpenAI Codex (gpt-6.3-astra), Blender und FFmpeg für die Überarbeitung der Hofecke, Bruchstücke, Harz, Lichtquellen, Bewegungswerte, Prüfungen und stumme Bewegungsprobe. Kein Bild- oder Videodienst und keine fremden Assets.

OpenAI Codex (gpt-6.3-astra) und Blender 5.3.1 für den Cult-Baukasten, sechs Oberflächen und die Zusammenstellung des Vorpostens. Eigene Vorlagen 07 und 10. Keine fremden Modelle oder Oberflächen.

Pausierter Vorversuch mit OpenAI Codex (gpt-6.3-astra) und Blender 5.3.1 für Wurzelbogen im Schacht, Brutbelag, Eier, Wandwulst, Fels und Nestaufstellung. Grundlage ist das eigene Bild 14. Harz wird aus dem Hof wiederverwendet. Keine fremden Assets.

## Fotografierte Oberflächen für den zweiten Durchgang · 01.01.2027

Abruf und Lizenzprüfung am 01.01.2027. Die fünf Materialdateisätze stehen unter [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). [Lizenz von ambientCG](https://docs.ambientcg.com/license/) und [Lizenz von Poly Haven](https://polyhaven.com/license). Verwendet werden die herunterladbaren Texturdateien in 1K. Die Vorschaubilder und Metadaten der Websites werden nicht übernommen.

| Quelle und Titel | Urheber laut Anbieter | Verarbeitung und Einsatz |
| --- | --- | --- |
| [ambientCG · Metal 063](https://ambientcg.com/a/Metal063) | ambientCG, Anbieter Lennart Demes | Farbe abgedunkelt und entsättigt, Rauheit und Höhen für Panzerstahl und abgeriebene Kanten |
| [Poly Haven · Rust Coarse 01](https://polyhaven.com/a/rust_coarse_01) | Foto Dimitrios Savva, Bearbeitung Rico Cilliers | Rost in stumpfes Rotbraun verschoben, als Lackschäden und Läufer auf Metall |
| [Poly Haven · Denim Fabric 04](https://polyhaven.com/a/denim_fabric_04) | Foto colormass, Bearbeitung Rico Cilliers | Gewebe in erdige Stofffarben umgefärbt und mit Schmutz kombiniert, Plane und Flicken |
| [Poly Haven · Concrete Floor Worn 001](https://polyhaven.com/a/concrete_floor_worn_001) | Foto Dimitrios Savva, Bearbeitung Rico Cilliers | Helligkeit und Relief an Stein der Ruine angepasst, Prüfboden und Keramik |
| [Poly Haven · Dry Mud Field 001](https://polyhaven.com/a/dry_mud_field_001) | Foto Rob Tuytel, Bearbeitung Rico Cilliers | Erdton abgedunkelt, Schmutz an Stoff und Bodenteilen |

OpenAI Codex (gpt-6.3-astra) für Auswahl, Anpassung, Modellierung, Skripte und Prüfung. Pillow und NumPy für die Texturverarbeitung, Blender 5.3.1 für Geometrie, Material und Nahaufnahmen. Nur die bearbeiteten Karten unter `art-source/export/world/fotos/` werden mitgeliefert.

### Oberflächen neu berechnen

Die gebauten Dateien sind direkt nutzbar. Für eine Neuberechnung das [1K-JPG-Archiv](https://ambientcg.com/get?file=Metal063_1K-JPG.zip) entpacken. Dazu für die vier in der Tabelle verlinkten Poly-Haven-Kennungen jeweils über `https://api.polyhaven.com/files/{Kennung}` die Einträge `Diffuse`, `Displacement` und `Rough` unter `1k → jpg → url` abrufen und als `{Kennung}_{Eintrag}.jpg` danebenlegen. [photos.py](../../art-source/world/photos.py) mit Python, Pillow und NumPy auf diesen Eingabeordner anwenden. Die Mischung verwendet fest gesetzte Zufallswerte. Keine Rohfotos im Archiv des Spiels.

OpenAI Codex (gpt-6.3-astra) und Blender 5.3.1 für zweite Hofprobe und Nahaufnahmen. Die gebrochenen Stufen, Stützen und Schalen sind eigene Geometrie. Sie verwenden die oben genannten bearbeiteten CC0-Fotomaterialien. ImageMagick für die Umwandlung der Prüfbilder in WebP.

01.01.2027 · OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 und ImageMagick für Gelege, Höhle, Befall, Bewegung, Nahaufnahmen und Prüfungen nach Bild 14. Die Nestmaterialien färben vorhandene CC0-Karten für Erde, Beton, Gewebe und Stahl um. Keine weiteren Fremdquellen.

01.01.2027 · Zweite Fassung des Nests mit OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 und ImageMagick. Eigene generierte Wurzelformen, Ringbrüche, Trümmer, Boden, Harznetze und Lichtprobe. Dieselben CC0-Fotokarten, keine neuen externen Inhalte.

01.01.2027 · Drei Hofzustände, Feldlicht, Küche, Werkbank, Trage, Karte, Markierungen und Leitungen mit OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 und ImageMagick. Interne Wiederverwendung von Hochkultur, Cult, Nest und den drei Pflanzenmodellen Schirmbaum_1200, Segelstaude_300, Segelstaude_540 samt T_Wetland.png aus jam/pflanzen (59df25d). Die Pflanzendateien bleiben in ihrem eigenen Paket. Bestehende CC0-Oberflächen, keine zusätzlichen externen Quellen.

01.01.2027 · A1 Räumer, eigener Entwurf ohne Bildvorlage. OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 und ImageMagick für Skript, Formen, Bewegungsprobe, Messungen und Bilder. Verwendet die Cult-Oberflächen mit den oben aufgeführten CC0-Fotos. Keine neuen fremden Assets.

01.01.2027 · Zweite Fassung von Ruine und sicherem Hof. OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 und ImageMagick für 17 Ausrüstungsteile, Einrichtung, Bewuchs, Stand- und Handpunkte, Bilder und Prüfungen. Eigene Wegmaske mit Python, NumPy und Pillow. Interne Wiederverwendung von SM_Schirmbaum_1200, SM_Segelstaude_300, SM_Segelstaude_540, SM_P_Moos, SM_P_UferRanke und SM_P_Kriecher mit T_Wetland.png aus jam/pflanzen (8f360c2). Unveränderte Pflanzenbibliothek und die oben genannten CC0-Fotomaterialien. Keine neuen fremden Quellen.

01.01.2027 · Soft Landing mit OpenAI Codex (gpt-6.3-astra), Blender 5.3.1, Python und ImageMagick. Eigene Kapsel, Luke mit Fallbewegung, Deck, Zufahrt, Eingang und Lichtprobe. Interne Wiederverwendung von Hochkultur, Cult, Quartier, Brut und Räumer. Pflanzen samt T_Wetland.png und Verweis auf den Baumsturz aus jam/pflanzen 8f360c2. Die vorhandenen CC0-Fotokarten werden weiterverwendet. Keine neue Fremdquelle.

01.01.2027 · OpenAI Codex (gpt-6.3-astra), Python und Blender 5.3.1 für die A1-Marker und Platzprüfung mit dem eigenen Räumer und dem internen Baumsturz aus jam/pflanzen 8f360c2. Keine neuen fremden Inhalte.

01.01.2027 · Soft Landing II mit OpenAI Codex (gpt-6.3-astra), Python, Blender 5.3.1 und ImageMagick. Eigene Einschlagspuren, Leitungen, Laub und verbogene Platten. Innenring und Laufwege beibehalten. Weitere interne Pflanzen aus jam/pflanzen 8f360c2 einschließlich Hohlstamm, Schleierbaum, Windtreppe, Netzbogen und Kriecher. Bestehende CC0-Fotomaterialien. Keine neue Fremdquelle.

01.01.2027 · Post Relief außen mit OpenAI Codex (gpt-6.3-astra), Blender 5.3.1, Python und ImageMagick. Eigene Mauern, Turm, Glocke und modellierte Schrift. Das Zeichen folgt den internen Vorlagen interface/anzeigen/teile/zeichen-an.webp und concept-art-titel/zeichen-11.png. Keine Texturkopie. Vorhandene CC0-Fotokarten, interne Baukästen und Pflanzen aus jam/pflanzen 8f360c2. Keine neue Fremdquelle.

01.01.2027 · Halle des Porters, Quartier, Schleuse und Wurzelschacht mit OpenAI Codex (gpt-6.3-astra), Python, Blender 5.3.1 und ImageMagick. Eigene Modelle, eigene angedeutete Formulare, Rückimport und Wegprüfung. Interne Wiederverwendung von Hochkultur, Brut, Landing, Lager und Quartier sowie der bereits erfassten CC0-Fotomaterialien. Keine neue Fremdquelle.

01.01.2027 · OpenAI Codex (gpt-6.3-astra), Python und Blender 5.3.1 für vier fehlende Gegnerpunkte im Schacht und die Prüfung von Typ, Abstand, Boden und freiem Raum. Keine neuen Modelle oder Fremdquellen.

01.01.2027 · Überarbeitung der Außenflächen, Bruchkante, Rammspuren und Schlafplätze mit OpenAI Codex (gpt-6.3-astra), Blender 5.3.1, Python und ImageMagick. Eigene Plattenbrüche, Streben, Schlammspuren, Gras, Mauerfelder, Flicken, Deckungen, Spinde, Matratzen, Stiefel und geschlossenes Geschirr. Interne Wiederverwendung der bisherigen Baukästen, vorhandener CC0-Fotomaterialien und der Pflanzenbibliothek jam/pflanzen 3cf786c samt Baumsturz und fester Grube. Keine neue Fremdquelle. OpenAI Codex und Python auch für die Einbauübersicht und die automatischen Prüfungen der Aufstellungen, Wege und Größen.

## Referenz Landedeck und Brustwehr · 01.01.2027

Nur für die getrennte Vergleichsszene. [Lizenz Poly Haven](https://polyhaven.com/license) und [Lizenz ambientCG](https://docs.ambientcg.com/license/) am 01.01.2027 geprüft. Aus den Assetdateien unter [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) werden folgende Teile bearbeitet.

- [Metal 063](https://ambientcg.com/a/Metal063) von ambientCG, Lennart Demes, sowie [Rust Coarse 01](https://polyhaven.com/a/rust_coarse_01) von Dimitrios Savva und Rico Cilliers und [Dry Mud Field 001](https://polyhaven.com/a/dry_mud_field_001) von Rob Tuytel jetzt in 2K. Eigene Lackierung und Verschleißmasken für Blech, nasse Erde und Korrosion.
- [Sand Rocks Small 01](https://polyhaven.com/a/sand_rocks_small_01) von Rob Tuytel und Rico Cilliers. Geometrie des gescannten Steinbetts reduziert, verkleinert und mit eigener Oberfläche als Geröll am Fuß der Wände eingesetzt.
- [Modular Electric Cables](https://polyhaven.com/a/modular_electric_cables) von Kuutti Siitonen. Einzelteile des Leitungssatzes in den Anschluss am Pfosten eingepasst und neu beschichtet.
- Interne Brustwehr mit zwei 86-cm-Feldern und Leuchte aus jam/pflanzen 92c30bd. OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 und Cycles, Python mit NumPy und Pillow für Konstruktion, Übertragung der Oberflächendetails, Materialbearbeitung, Messung und Vergleich. Keine Bildgenerierungsanfrage.
- [DejaVu Sans Bold](https://dejavu-fonts.github.io/License.html) aus dem System unter der Bitstream-Vera-Lizenz mit DejaVu-Ergänzungen, nur für gerasterte Bildüberschriften. Keine Schriftdatei im Projekt. Alle Markierungen im Spielmotiv sind selbst gezeichnet. ImageMagick diente der internen Bildkontrolle.

01.01.2027 · OpenAI Codex (gpt-6.3-astra), Blender 5.3.1 mit Cycles, Python, Pillow, NumPy und ImageMagick für den zweiten Materialvergleich an Lampe, Landedeck, Quartier, Halle und Hof. Vorhandene CC0-Fotos und Modelle wie oben, keine neue Fremdquelle und keine Bildgenerierungsanfrage.

01.01.2027 · OpenAI Codex (gpt-6.3-astra), Python mit NumPy und Pillow, Blender 5.3.1 mit Cycles und ImageMagick für die dritte Materialprobe. Eigene Oberflächen, Masken für Beschläge und Laufspuren, Rückleseprobe und Vergleichsbilder. Wiederverwendung der oben erfassten CC0-Quellen und des vorhandenen Betonfotos Concrete Floor Worn 001. Keine neue Fremdquelle und keine Bildgenerierungsanfrage.

## Ausbau der Spielmodelle · 01.01.2027

OpenAI Codex (gpt-6.3-astra), Python mit Pillow und NumPy, Blender 5.3.1 und Cycles, ImageMagick zur Kontrolle. Neue eigene Prozeduren für Holz, Emaille, Leder, Papier, Bronze, Gummi, Talg, Haut und Chitin. Bestehende CC0-Fotos, DejaVu Sans Bold für Vergleichsbilder und interne Aufstellungen wie zuvor. Kein neuer externer Inhalt und keine Bildgenerierungsanfrage. Erste Lieferung mit Tisch, offenem Geschirr, Besteck, Bänken, Betten, Spinden, Schlafplätzen und Lagerteilen. Die geprüfte Bodenmaske ist in der Materialliste für den Abstieg enthalten.

Zweiter Quartierdurchgang mit denselben Werkzeugen. Von Hand berechnete Falten, Stoffstärke, Kanten und Gebrauchsspuren. Keine Simulation und keine neuen Fremdquellen.

Landedeck und Nordtor mit denselben Werkzeugen. Die freigegebenen Deckteile, das Kabelstück, die Steinchen und die Brüstung aus 92c30bd sind nun im Spielbestand. Quellen und Lizenzen wie für die Deckprobe. Eigene Ergänzungen für Emailleeinlagen, Ziffernvarianten, Halter und Montage. Keine zusätzlichen Fremdquellen.

Innenhof und Zeichen mit denselben Werkzeugen. Eigene Ergänzungen an den Beschlägen, Küchen- und Werkstattteilen. Wiederverwendung des bereits erfassten Emailleblechs für verwitterte Bauteile. Keine neuen Fremdquellen.

Halle mit neuen Metallklammern, Glas und Bogenprofilen, Geometrie und Vergleichsbilder von Codex mit Python und Blender. Gleiche Werkzeuge und bereits verzeichnete Quellen.

Schleusenrippen, Leitungen, Schachtleuchten und Sichtprüfung mit Blender und Python. Gleiche Werkzeuge und bereits verzeichnete Quellen.

Höhlenwand, Wurzelstreben, Chitin und Feuchteverteilung mit Python und Blender. Gleiche Werkzeuge und bereits verzeichnete Quellen.

Räumer, Materialtrennung und Bewegungsprobe mit Blender und Python. Gleiche Werkzeuge und bereits verzeichnete Quellen.

Farbprüfung von Nest und Schacht mit OpenAI Codex, Blender und ImageMagick. Acht Farbrezepte korrigiert, keine neuen Fremdquellen.

OpenAI Codex, Blender Cloth, Python und Cycles für die beiden Stoffproben, Anpassung und Prüfung der acht Spielmodelle. Keine neuen Fremdquellen.

OpenAI Codex, Python, Blender Cycles, NumPy und Pillow für Bruchschalen, Hallenbögen, Feuchte- und Oxidmaske, Detailstufen und Vergleiche. Keine neuen Fremdquellen.

OpenAI Codex, Python und Blender Cycles für den zweiten Nestdurchgang mit Harz, gefurchtem Holz, Polstern und Licht. Projektvorlagen 14-nest.webp und hirte-b-01.webp als Farb- und Formreferenz. Keine neuen Fremdquellen.

OpenAI Codex, Blender und Python für Handläufe, Fensterbögen, Kran, Emaille, Wachstropfen, Flammen und optimierte Detailstufen. Vorhandene Karten und Lizenzen bleiben gleich.

OpenAI Codex, Blender und Python für die Pfeilerblenden, die matte Schleusendecke, Schachtprofile, Wurzelfurchen, Freiraumprüfung und Vergleichsbilder. Keine neuen Fremdquellen.

OpenAI Codex, Python und Blender Cycles für die verzweigten Wurzeln an der Deckung, Harzfäden und die Lichtabstimmung nach 14-nest.webp. Alle Karten stammen aus dem bisherigen Stand.

OpenAI Codex (gpt-6.3-astra), Python, NumPy, Blender 5.3.1 mit Cycles und Pillow für Leuchten an Treppe, Kran und Schrein, Lichtpositionen, Prüfung der exportierten Oberflächen, Berechnung der Überlappungen und Bildvergleiche. Keine neuen fremden Modelle, Texturen oder Bilddienste.

OpenAI Codex (gpt-6.3-astra), Python, Blender 5.3.1 mit Cycles, NumPy und Pillow für die drei Fernziele, die Hügelkulisse, den eigenen Sternenhimmel, Standplätze, Kamerafahrt und Sichtprüfung von H9. In den Prüfbildern wiederverwendet sind die projektinterne Brüstung, Spare als Platzhalter aus jam/modelle 548e8d34 sowie die südliche Pflanzengruppe und der tote Baum aus jam/pflanzen e0e3625f. Keine neuen fremden Quellen. Die bisherigen Materialnachweise gelten weiter.

OpenAI Codex (gpt-6.3-astra), Python, NumPy, Pillow und Blender Cycles für kleinere und schwächere, ungleich verteilte Sterne. Gleiche Quellen wie bei der Dachprobe.

Tender Ovid, Kostümprobe. OpenAI Codex (gpt-6.3-astra), Python, Blender 5.3.1 mit Cycles, NumPy und Pillow für Stoffmuster, Oberkörper, Hut, Brustzeichen, Gewichte, Schnittprüfung, FBX und Bildvergleich. Aus dem Projekt stammen Spares Skelett und Körpermaße aus jam/modelle 548e8d34 sowie der Entwurf ovid-04.webp aus main f6650e68, als Ausschnitt links im Vergleich. Goldbahnen, Flammen, Stoff und Materialschaltungen sind neu erzeugt. Keine fremden Modelle, Kopfdaten, Texturen oder neuen Bilddienste.

Tender Ovid, zweite Probe. OpenAI Codex (gpt-6.3-astra), Python, NumPy, Pillow und Blender Cycles für die entspannte Armhaltung, eigene Stoffberechnung in Blender, Brokat, Goldborten, Gebrauchsspuren, Ärmel, Manschetten, Gürtel und den erneuten Vergleich mit ovid-04.webp. Die internen Quellen entsprechen der ersten Probe. Keine neuen fremden Assets oder Bilddienste.

Keeper Hobday und Lowe, erste Kostümproben. OpenAI Codex (gpt-6.3-astra), Python, Blender 5.3.1 mit Cycles, NumPy und Pillow für Schnitt, Stoffe, Nähte, Rüstung, Helm, Handschuhe, Namensschild, Posen, Gewichte, Prüfung, Export und Vergleiche. Wiederverwendet sind die projektinternen Skelett- und Rumpfmaße von Spare aus jam/modelle 548e8d34 sowie Modellbau-, Studio- und Exportfunktionen der Ovid-Probe 60f57fb. Die Vergleichsbilder verwenden Ausschnitte aus npc-02.webp und ovid-04.webp aus main 984d552. Die drei Gewebe und die Buchstaben auf dem Schild wurden per Skript erstellt. Keine neuen fremden Assets, Schriftarten, Kopfdaten oder Bilddienste.

Kerngebiet, Bodenform und gemeinsame Höhenabfrage. OpenAI Codex (gpt-6.3-astra), Python und NumPy für Relief, Wegprofile, Ufer, Wurzelhügel, 16-Bit-Höhenkarte und fünf Masken. Pillow zum Gegenlesen. Projektintern stammen die Maße aus karte/karte.md auf main 0f0f44f2 und dem Außenbau, die 572 Standorte und fünf Linien aus kern-hain.json und core.py auf jam/pflanzen 026aeb8. Keine fremden Daten oder Bilddienste.

Kerngebiet, Kacheln und Dachbilder. OpenAI Codex (gpt-6.3-astra), Python, NumPy, Pillow und Blender 5.3.1 mit Cycles für Geometrie, drei Detailstufen, Wasserlinien, Fernberge, Test des Laders, Prüfung und zwei Aufnahmen. Wiederverwendet sind die projektinternen Dach- und Fernmodelle, Spare aus 548e8d34, Wald und Wahrzeichen aus jam/pflanzen 026aeb8 sowie Bodenmischung und Pflanzenskripte aus f44feaf2. Die Dachprobe verwendet die in diesem Pflanzenpaket dokumentierten Modelle und Materialien. Für den Boden insbesondere [Forest Floor](https://polyhaven.com/a/forest_floor) und [Ground037](https://ambientcg.com/a/Ground037), beide CC0 1.0, über die gepackten Karten in Ufer.blend. Die vollständigen Quell- und Lizenzangaben stehen in _bmad-output/pflanzen/ki-und-assets.md auf f44feaf2. Keine weiteren Fremdassets, Bilddienste oder externen Höhendaten.

### Trockene Hügel im Kerngebiet

OpenAI Codex (GPT-6.3 Astra) hat die Nässe aus Geländeform und Ufer berechnet, die Bodenmischung mit dem Pflanzenpaket abgeglichen und das Gegenstück für Unreal geschrieben. Python mit NumPy und Pillow, Blender 5.3.1 mit Cycles und glslangValidator für die Prüfung. Wiederverwendet sind die eigene Steinfarbe Stone_C, die bisherige Sumpfprobe mit den dort erfassten freien Bodenbildern und die Besetzung der Dachprobe. Keine weiteren Fremddaten oder Bilddienste. Die neue Farbmaske und die Angaben zum Material erhöhen den Export um 118.292 Bytes.

### Bestandsaufnahme Spielkern

OpenAI Codex (GPT-6.3 Astra) hat Questtexte, Orte, Stücklisten und Szenendaten im Projekt abgeglichen. Keine neuen Modelle oder Fremddaten. Die für die Bodenprobe verwendete Fassung von silt.py ist mit jam/pflanzen 83992f8d veröffentlicht.

### Reparaturen und Vorräte

OpenAI Codex (GPT-6.3 Astra) mit Python und Blender 5.3.1 für Modelle, Materialzuordnung, Schaltlisten und Prüfbilder. Wiederverwendet sind die eigenen Beschläge, Cult-Sockel, Uhrfeder und Weltlisten. Keine neuen fremden Daten. Alle drei Stufen der 18 FBX auf Maße, Gruppen, Hüllen, UV und Normalen geprüft. 17.920 / 7.868 / 3.676 Dreiecke pro Satz, 77 Platzierungen und neun Lichtpositionen. Die Blender-Proben zeigen isolierte Baugruppen unter zwei Studiolichtern.

### Schrein und Übergabe

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 und Python für die Bettung mit schwenkbaren Riegeln, Opfergaben, Siegelablage und Steinsetzung. Wiederverwendet sind Cult-Schrein, Quartierkerzen, Siegel aus service und der Stock-Anschluss aus dem internen Gewehrplan. Keine neuen fremden Daten. 5.754 / 2.414 / 1.048 Dreiecke pro Satz, fünf FBX mit 326.092 Bytes, 22 Platzierungen und 29 Lichtquellen vor dem Endhof. Waffen selbst sind nicht enthalten.

### Nahfassung der Reparaturen

OpenAI Codex (GPT-6.3 Astra) hat mit Python, Pillow, NumPy und Blender 5.3.1 zwei eigene Oberflächenkarten, Buchstaben, Blechkanten, Schweißnähte, Scharniere, Verschlüsse, einzelne Verbandrollen und Patronen sowie die Standproben gebaut. Orientierung am Stahl der eigenen Rettungsdrohne und am Landedeck. Keine neuen fremden Daten. Das Material trennt unter anderem brüniertes Metall, Guss, Messing, Ölränder, Lack, Gummi, Stoff und Ruß. Die 18 FBX belegen 1.732.600 Bytes bei 39.550 / 16.370 / 7.754 Dreiecken je Satz. Die Bilder zeigen die echten Standorte mit umliegenden Bauteilen in Blender. Die Fernlandschaft ist ausgeblendet. Prüfung mit dem Importskript von jam/bau 37a26524 ohne Unreal und ohne Abweichungen.

### Nahfassung der Übergabe

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 und Python für die neuen Auflagen, Scharniere, Messingbeschläge, Siegel, Schrift und Bruchsteine. Das Modell verwendet die beiden Karten von service und die bereits erfassten Betonbilder. Keine neuen fremden Daten. Vergleich vor der Stütze in der tatsächlichen Hofgeometrie, Nahprobe und Südmauer ohne Gewehr. 12.770 / 5.468 / 2.310 Dreiecke pro Satz, fünf FBX mit 580.716 Bytes. Importtest mit jam/bau 37a26524 ohne Unreal ohne Abweichungen.

### Höhen im Kernwald

OpenAI Codex (GPT-6.3 Astra), Python und NumPy für Einschnitte, Dämme, Felsrücken, Wurzelwälle, gestaffelte Kuppen und Ufer. Die Höhen und Gewichte verwenden weiterhin die eigenen Baumpositionen von jam/pflanzen 026aeb8. Keine neuen fremden Daten. Die sichtbaren Wege entstehen auf jam/pflanzen.

### Kollision und Dachblick im gestaffelten Gelände

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 und Python für die 28 Geländekacheln, den Uferzuschnitt, unregelmäßige Fernberge und die Kameraprüfungen. Interne Wiederverwendung des bestehenden Waldstands, der Dachbrüstung und der Rüstungen als Stellvertreter. Keine neuen fremden Daten. Die drei Geländestufen mit Wasser und Vorbergen haben 176.204 / 89.538 / 65.582 Dreiecke. Die drei fernen Rücken im eigenen Modell SM_Horizon_Ridge haben zusammen 3.840 Dreiecke.

### Untere Ebene, Nest und Dachweg

OpenAI Codex (GPT-6.3 Astra), Python, NumPy, Pillow und Blender 5.3.1 für Wände, Boden, Beschläge, Aufzug, Dachweg, Lichtquellen und Bilder am Einsatzort. Eigene Küstendaten und das Verfahren aus der internen Karte für den Planeten. Wiederverwendet sind Hochkultur, Bastion, Landedeck, Brut und Versorgung. Keine neuen fremden Daten. 13 FBX mit 1.804.076 Bytes, 44.124 / 20.096 / 4.132 Dreiecke pro Satz. 585 Platzierungen mit 135 Lichtquellen einschließlich Schaltzuständen. Importtest mit jam/bau 37a26524 ohne Unreal.

### Hof nach der Welle und Anflug

OpenAI Codex (GPT-6.3 Astra), Python und Blender 5.3.1 für Sechsradfahrzeuge, Gewehrhalter, Ausgabe, Papierstapel, Absperrung und Planet. Eigene Küste aus passage und Materialtafel aus service wiederverwendet. Eigene Buchstaben aus mill.py in lettering.py für Aufkleber und Hobdays Gesuch. Keine neuen fremden Daten. Sechs FBX mit 2.500.888 Bytes, 89.600 / 33.876 / 6.440 Dreiecke pro Satz. 20 Platzierungen mit 9 Lichtquellen. Importtest mit jam/bau 37a26524 ohne Unreal.

### Abend über dem Hain

OpenAI Codex (GPT-6.3 Astra), Python und Blender 5.3.1 für zwei gerichtete Lichter und Prüfung der 21 Nebelfelder. Eigene bisherige Dachprobe und teaminterner Wald mit Nebel aus plants/hain wiederverwendet. Keine neuen fremden Daten. 868 Bytes für die zusätzliche Liste, keine neuen Modelle. Import ohne Unreal geprüft.

### Zweiter Durchgang von Werkstatt bis Dach

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python, NumPy und Pillow für die glatte Keramik, das Licht, das Schrankblech, selbst gezeichnete Beschriftung, reparierte Dachplatten und die gemeinsame Küste. Eigene Karte geglättet und eigene Ausstattung aus dem Hof wiederverwendet. Keine neuen fremden Daten. 17 FBX mit 2.208.444 Bytes, 53.652 / 24.368 / 5.052 Dreiecke pro Satz. 612 Platzierungen und 63 einzelne Lichter. Die früheren Wandfelder mit je zwei Lichtschlitzen entfallen. Sichtprüfung in Blender und Importprobe ohne Unreal.

### H8 · Ringbruch

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python und Pillow für die Teilung der bestehenden Ringbögen, feste Fallbahnen, sichtbare Zustände, Einbau und Prüfung. Teaminterne Zeitwerte und Landefläche der Brutmutter, alte Höhle und bereits aufgeführte CC0-Materialien aus fotos wiederverwendet. Keine neuen fremden Daten. Fünf FBX mit 351.596 Bytes, 4.952 / 2.244 / 1.352 Dreiecke pro Satz. 28 Platzierungen ohne Kollision. Import ohne Unreal geprüft.

### Gemeinsame Fallprobe

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python, NumPy, Pillow und FFmpeg für die Korrektur einer Fallbahn, die Prüfung der exportierten Dreiecke und den stummen Film. Teaminterne Brutmutter aus d4efeef1 mit Körper, Drop, Texturen, Posen, Kontaktzeiten und Deckungsplätzen für die Prüfung verwendet. Blick vom Eingang und Kameraschwenk nach der internen Filmprobe. Der Ring folgt den endgültigen Weltbahnen. Kein neuer Fremdinhalt und keine Kopie des Gegners im Weltpaket.

### Ausstattung und Ferne

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python und Pillow für die letzten Modelle im Kern, Lichtquellen, Aufstellung, Prüfungen und Bilder. Wiederverwendet sind die eigenen Feldlampen, Sichtschutzstoffe, Bodenleuchten, Lastwagen und Materialkarten sowie die bereits aufgeführten CC0-Karten der Höhle. Keine neuen fremden Daten. 18 FBX mit 1.393.352 Bytes, 27.888 / 13.666 / 5.004 Dreiecke pro Satz. 278 Platzierungen und 26 Lichter einschließlich schaltbarer Teile. Importprobe ohne Unreal.

### Rumpf und Räder

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python, NumPy und Pillow für die Trennung des eigenen outlook-Trucks, Lenkausschnitt, Sitzplätze, Rücklichter, Aufstellungen und Freigängigkeitsprüfung. Dieselben Karten aus service. Keine neuen fremden Daten. Rumpf und gemeinsames Rad zusammen 1.284.120 Bytes. Komplett montiert 51.176 / 23.760 / 4.288 Dreiecke pro Truck. Importprobe ohne Unreal.

### Bodenprobe mit Wegstein

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 und Python für die Anbindung der internen Bodenmischung aus f7165081. Die vorhandene T_Wegstein.png bleibt im Pflanzenpaket. Keine neue Fremdquelle und keine zusätzlichen Spielbytes.

### Gewölbe, Werkbank und Dachweg

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python, NumPy und Pillow für Wurzeln, eigene Borkenkarten, Licht, Dachrisse, Kontaktprüfung und Vergleichsbilder. Die Form der Rindenschuppen orientiert sich am teaminternen Rinde.hlsl und Schirmbaum aus f7165081. Die vorherigen Griffprofile stammen aus f4f777c1. Teaminterne Brutmutter aus 3ef47a3 mit den Werkzeugen aus d4efeef1 geprüft. Die Prüfbilder nutzen außerdem die bereits aufgeführten CC0-Oberflächen. Keine neuen fremden Daten und kein Gegner im Weltexport.

### Größenprüfung des Weltexports

OpenAI Codex (GPT-6.3 Astra), Python und Pillow für die Rangliste der 20 größten Dateien, den Vergleich einzelner Bildkanäle und Vorschläge zur späteren Prüfung in Unreal. Nur eigene Exportdaten ausgewertet. Keine Änderungen an Spielinhalten und keine neuen Fremddaten.

### Probe zur Kanalbelegung

OpenAI Codex (GPT-6.3 Astra), Python und Pillow für einen externen Packversuch und pixelweisen Rückvergleich der eigenen Steuerkarten. Kein geändertes Bild im Projekt, keine Änderung am Import und kein neues Fremdmaterial.

### Rundgang vom Absturz bis zum Dach

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python, NumPy und Pillow für die Sichtprüfung, Modellierung von Gang und Aufzug, prozedurale Kalk-, Feuchtigkeits- und Schieferkarten, Prüfbilder und Exportkontrolle. Eigene Rauschfunktionen aus dem Nest und vorhandene Beschläge und Metalloberflächen wiederverwendet. Für die Vorschauen kamen die bisherigen Teamdaten und bereits dokumentierten CC0-Oberflächen zum Einsatz. Keine neuen Fremddaten oder externen Bilddienste. [Vergleich und Messwerte](rundgang.md)

### Sockel, Dachrampe und Tischlampe

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 und Python für sechs neue Modelle, die schmalere Kabelführung, das Schieferrelief am Dachweg, Aufstellung, zwei Lichtquellen und die Messung der Laufbreite und der Lichtwege an exportierten Modellen. Wiederverwendet wurden die eigenen Kalk- und Schieferkarten des ersten Rundgangs sowie die vorhandenen Materiallisten und Beschläge. Keine neuen Bilder, Fremdmodelle oder Oberflächen. [Messwerte und Prüfweg](rundgang.md#zweiter-durchgang)

### Prüfbilder zum zweiten Rundgang

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1, Python und Pillow für drei [Vergleichsaufnahmen](rundgang.md#zweiter-durchgang) der vorhandenen Szenen aus den bisherigen Kamerapositionen. Die WebP-Dateien dienen nur der Sichtprüfung. Keine neuen Oberflächenkarten oder Fremddaten.

### Werkstatt im Innenhof · Einzelprobe

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 und Cycles, Python mit Pillow, NumPy und OpenCV für Recherche, eigene Modelle, Werkstoffe, Prüfungen und Aufnahmen. Wikimedia Commons diente nur zum Betrachten von Werkbänken, Werkzeugen, Kerzen, Wandbrüchen, Pflaster, Schweißnähten und Kabeln. Keine Referenzfotos in den Modellen, Texturen oder im Repository.

Verwendete Originaldaten von Poly Haven gemäß [Lizenz](https://polyhaven.com/license) unter [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Die Scans liefern Materialdaten für selbst konstruierte Formen. [Concrete Floor Damaged 01](https://polyhaven.com/a/concrete_floor_damaged_01) für die Bodenplatten, [Chipped Concrete](https://polyhaven.com/a/chipped_concrete) für die Mauer, [Rusty Metal 02](https://polyhaven.com/a/rusty_metal_02) für Stahl und Lack, [Wood Table Worn](https://polyhaven.com/a/wood_table_worn) für das Holz, [Denim Fabric 04](https://polyhaven.com/a/denim_fabric_04) für Gewebe und [Forest Grove](https://polyhaven.com/a/forest_grove) als Umgebungslicht. Der Ansatz mit Scanrelief und verschiedenen Auflösungen und vier der Quellen kommen aus der Bruchstelle auf jam/pflanzen c02cbd81. Keine fremden Modelle.

### Werkstatt und Schrein · zweite Probe

OpenAI Codex (GPT-6.3 Astra) für den [Einzelvergleich](werkstatt-02.md), Modellierung, Skripte, Materialkarten, Beleuchtung und Prüfungen. Blender 5.3.1 mit Stoffsimulation und Cycles, Python mit NumPy, OpenCV und Pillow. Context7 für die Blender-Anleitung. Die Gesuche nutzen ein selbst geschriebenes Strichalphabet. Wiederverwendet wurden der Aufbau und die oben genannten fünf CC0-Scans und das Waldlicht der ersten Probe. Wikimedia Commons, die verlinkten Anleitungen und Spielansichten dienten ausschließlich zum Anschauen und Nachlesen. Keine fremden Modelle, Schriften, Referenzbilder oder zusätzlichen Fremddaten übernommen.

### Werkstatt und Schrein · dritte Probe

OpenAI Codex (GPT-6.3 Astra), Blender 5.3.1 mit Cycles und Cloth, Python, NumPy, OpenCV und Pillow für [Form, Werkstoffe, Licht und Bildvergleich](werkstatt-03.md), die Rückleseprüfung und die [Größenrechnung](weltgroesse.md). Die Simulation von Probe 02 dient als Ausgangspunkt für die Auflage des Tuchs. Die fünf oben genannten Poly-Haven-Scans und das Waldlicht bleiben unverändert unter CC0. Die Frässpuren kombinieren das bestehende Metallrelief mit selbst erzeugten Spuren. Die Schrift ist eine Weiterentwicklung des eigenen Strichalphabets. Echte Werkzeuge, Späne, Kannen und Kerzen auf Wikimedia Commons sowie die im Vergleich verlinkten Anleitungen und Spielansichten dienten der Sichtprüfung. Keine fremden Vergleichsbilder, neuen Modelle, Schriften oder Bilddienste.

### Modellwechsel und Abschluss der dritten Probe · 02.01.2027

Ab dem 2. Januar 2027 übernimmt Google Antigravity mit Gemini Neon (High) den Arbeitsthread nach dem Abbruch des vorherigen Laufs. Für die bereits vollständig gerenderte dritte Probe führte Gemini Neon die abschließende Sichtprüfung aller 21 Originalaufnahmen, den Lauf von `verify.py` und `pictures.py` (Lichtmessung und Erzeugung der 21 WebP-Prüfbilder), die Ergänzung der offenen 50-cm-Befunde in [werkstatt-03.md](werkstatt-03.md) und [uebergabe.md](uebergabe.md) sowie die Übergabe an die 3D-Leitung durch. Keine neuen fremden Modelle, Oberflächen, Schriften oder Bilddienste.

### Bodenriss-Einzelprobe · 02.01.2027

Google Antigravity mit Gemini Neon (High), Blender 5.3.1 (Cycles High-to-Low Baking mit adaptivem Cage, `delaunay_2d_cdt`), Python, NumPy, OpenCV und Pillow für die [1 × 1 m Bodenriss-Einzelprobe](bodenriss-01.md) ([bodenriss_probe.py](../../art-source/world/werkstatt/bodenriss_probe.py)), den Rückimport- und UV-Test sowie die sieben 1800 × 1012 Prüfbilder (WebP). Wiederverwendet wurden ausschließlich die bereits erfassten Poly-Haven-CC0-Quellen `concrete_floor_damaged_01` (Diffuse, Displacement, Rough) und `forest_grove_hdri.hdr` aus der Werkstatt-Probe. Über 20 Fotos auf Wikimedia Commons sowie die verlinkte Blender-Anleitung dienten ausschließlich zur Sichtung und zum Nachlesen; keine fremden Bilder, Modelle oder Texturen wurden gespeichert oder übernommen.

### Bodenriss-Einzelprobe · Blau-Korrektur · 02.01.2027

Google Antigravity mit Gemini Neon (High), Blender 5.3.1, Python, NumPy, OpenCV und Pillow für [Stand 08](bodenriss-02.md) (Ursachenmessung, entsättigtes warmes Prüftageslicht, unbeleuchtete Albedo-Nachweisbilder, größere Plattenbruchstücke, feinere Krümel, saubere Schnittkante am Prüfblock, neun neue 1800 × 1012 WebP-Prüfbilder). Dieselben bereits erfassten Poly-Haven-CC0-Quellen, keine neuen fremden Modelle, Texturen, Schriften oder Bilddienste.

### Putz- und Wandbruch-Einzelprobe · 02.01.2027

Google Antigravity mit Gemini Neon (High), Blender 5.3.1 (Cycles High-to-Low Baking mit Cage, `delaunay_2d_cdt`), Python, NumPy, OpenCV und Pillow für die [1 × 1 m Putz- und Wandbruch-Einzelprobe (Stand 03)](putz-01.md) ([putz_probe.py](../../art-source/world/werkstatt/putz_probe.py)), das gemeinsame Prüflicht ([prueflicht.py](../../art-source/world/werkstatt/prueflicht.py)), die kachelnde 512er Sand-/Quarz-Detailkarte, den Rückimport- und UV-Test sowie die 13 Prüfbilder (1800 × 1012 WebP, inklusive gemeinsamer Ansicht über dem freigegebenen `bodenriss08`-Boden und reinem Albedo ohne Licht). Wiederverwendet wurden ausschließlich die bereits erfassten Poly-Haven-CC0-Quellen `concrete_floor_damaged_01` (Diffuse, Displacement, Rough) und `forest_grove_hdri.hdr`. Über 20 Fotos auf Wikimedia Commons sowie NPS Preservation Brief 21 und die Blender-Baking-Anleitung dienten ausschließlich zur Sichtung und zum Nachlesen; keine fremden Bilder, Modelle, Texturen oder Schriften wurden gespeichert oder übernommen.

### Putz- und Wandbruch-Einzelprobe · Korrekturrunde 04 · 02.01.2027

Google Antigravity mit Gemini Neon (High), Blender 5.3.1, Python, NumPy, OpenCV und Pillow für [Stand 04](putz-02.md) (echte 3D-Steinquader im tiefen Mörtelbett, organische Schollen-Bruchkante mit leicht abgehobener Scholle und parallelem Ablöseriss, unregelmäßige Risse plus durchgehender Wandriss, Wegfall des Fugenkreuzes, 13 neue 1800 × 1012 WebP-Prüfbilder). Dieselben bereits erfassten CC0-Quellen; weitere Fotos freigelegten Mauerwerks auf Wikimedia Commons wurden ausschließlich betrachtet, nichts gespeichert oder übernommen.

### Werkstatt-Kleinteile · Schraubendreher, Kerzen, Siegel & Schablone · 02.01.2027

Google Antigravity mit Gemini Neon (High), Blender 5.3.1 (Cycles Baking mit adaptivem Cage), Python, NumPy, OpenCV und Pillow für [Punkte 3–5](kleinteile-01.md): vier einteilige Schraubendreher ([schraubendreher_probe.py](../../art-source/world/werkstatt/schraubendreher_probe.py), gemeinsamer 1K-Kartensatz) sowie Bienenwachskerzen, organische Wachssiegel, gefaste Sechskantbolzen, geknickte Faserpapier-Gesuche und Militär-Schablone `PR 04` ([kleinteile_probe.py](../../art-source/world/werkstatt/kleinteile_probe.py)). Für das gerasterte Schriftbild der Gesuche und Schablone dienten lokal installierte freie GNU-FreeFont-Systemschriften (`FreeSans`, `FreeSerif`, `FreeMono`, GPLv3+ mit Font-Ausnahme); keine Schriftdatei im Repository. Wiederverwendet wurde das gemeinsame CC0-Prüflicht (`forest_grove_hdri.hdr`). Fotos auf Wikimedia Commons dienten ausschließlich zum Betrachten, nichts gespeichert oder übernommen.
