# Gegner im Spielkern

Seit dem 1. Januar 2027 entsteht die Geometrie in diesem Projekt. OpenAI Codex (GPT-6.3 Astra) in T3 Code liest die Entwurfsentscheidungen und die Spieldaten, schreibt Python für Modellierung, Werkstoffe, Bewegungen und Prüfung und beurteilt lokale Blender-Renderings. Memex dient zum Nachschlagen und Festhalten der Entscheidungen.

Die Entwurfsvorlagen kommen aus dem eigenen Bereich Concept Art Figuren. Für den Hirten gilt `hirte-b-01.webp` mit der späteren Entscheidung zum Stab. Die Herkunft der Zeichnung steht im dortigen KI-Protokoll. Nur der Vergleich zeigt die Zeichnung. Das Modell verwendet keine Bildausschnitte als Texturen.

Die Skripte verwenden die eigenen Blender-Hilfen aus `art-source/lib` und das Verfahren für gekachelte Oberflächen und Knochenprüfungen von The Porter 02 und der Brutmutter. Blender, Python, NumPy und ImageMagick dienen als Werkzeuge. Keine externen Modelle oder Werkstoffe und keine neuen Bildanfragen.

Für Hirte 02 hat OpenAI Codex (GPT-6.3 Astra) die Körperhaltung zur gleichen Vorlage überarbeitet. Die Studie verwendet die eigene Kopfform, neue anatomische Volumen und Blenders Voxel Remesh. Der Vergleich enthält die eigene Zeichnung links und zwei lokale Renderings. Die ebenfalls begonnene und angehaltene Schützenstudie beruht auf dem eigenen Waffenbogen `volk-waffen-01.webp`. Keine weiteren KI-Werkzeuge oder fremden Quellen.

Die ausgearbeitete Oberfläche zu Hirte 02 entsteht mit Codex und Blender. Die eigene Körperstudie ist die Grundlage. Die Berechnung der Normalenbilder folgt dem Verfahren des eigenen Porter aus `f67c998`. Die Trennung von Guss, Lack und Messing beim eigenen Geschütz aus `42e8652` dient als Vergleich. Poren, Metallabrieb, Leder, Bernstein, Wurzelholz und Knochen entstehen hier aus neuen Formeln und lokalem Material. Die Zeichnung bleibt auf den Vergleich beschränkt.

Die Bewegungsfassung nutzt dieselben Werkzeuge. Codex und Blender passen den Griff mit einem Booleschen Schnitt an, bauen Lider, Skelett und Bewegungen und prüfen Kontakte. Für die Fernansicht dienen die projekteigenen Landschaften `16-sumpf.webp` und `17-sumpfland.webp` sowie der eigene Entwurf zum Goldenen Schirmbaum als Referenzen. FFmpeg erstellt den stummen Film.

Die zweite Schützenprobe entsteht in Blender mit Codex. Sie übernimmt vom Hirten die Kopfform, das Hautrelief, Schulterplatten und Schienen. Aus der eigenen angehaltenen Studie stammen Schaft, Lauf und Mündung des Gewehrs. Schloss, Messingzier, Abzug, Arme und Hände folgen der eigenen Vorlage B in `volk-waffen-01.webp`. Der Vergleich zeigt links einen Ausschnitt aus diesem Bogen.

Für den neuen Sichttest nutzt Codex die projekteigene Ansicht `Kernwald-Wald.webp` und die Licht- und Kamerawerte aus `jam/pflanzen` bei `183cb813`. Blender rendert die Fernfigur mit zwei Sonnen und das Kapsellicht. Pillow montiert die unvergrößerten Ausschnitte. Das Waldbild dient allein der Prüfung.

Für den fertigen Schützen nutzt Codex die eigenen Skelett- und Prüfskripte von Hirte 02. Die Materialien werden direkt geteilt. Das längere Gewehr mit Knochenmündung folgt der Rückmeldung zur eigenen Vorlage B. Die Bilder und der stumme Film entstehen lokal mit Blender, ImageMagick, Pillow und FFmpeg. Der Waldvergleich beider Kröten verwendet bei 25 m nun die mittlere Stufe.

Läufer 02 nutzt die projekteigenen Geometriebausteine aus `art-source/beetles/runner.py` und `variants.py`, den Bindestand des Exports aus `beetle_runner` und die 13 Bewegungen aus `beetle_runner.blend`. Die Probe enthält links die eigene A1-Vorlage aus dem Artenbogen. Der ursprüngliche Nachweis steht im Bereich Modelle. OpenAI Codex (GPT-6.3 Astra) und Blender haben die unteren Plattenkanten und Aufhängungen überarbeitet, Fühlerrippen und Flechten ergänzt und die Formen für Schilf und Feuerstein erstellt. Die zehn prozeduralen Oberflächen folgen der Arbeitsteilung von The Porter 02 und der Brutmutter. Für den Platzbedarf wurden die Optionen und die Kurvenauswahl der installierten Blender-FBX-Erweiterung geprüft. Beim Export werden unveränderte Standardwerte ausgelassen. Es werden keine Teile der Erweiterung ausgeliefert. Dieselbe Waldvorlage wie bei den Kröten, keine neuen Bildanfragen.

Der Spucker 02 übernimmt die eigenen A4-Bausteine aus `runner.py` und `variants.py`, den Bindestand des Exports aus `beetle_spitter` und die elf Bewegungen aus `beetle_spitter.blend`. Der Vergleich nutzt die eigene A4-Vorlage aus dem Artenbogen, deren Herkunft im Bereich Modelle beschrieben ist. Codex und Blender ergänzen die gefaltete Kehle mit Adern, verstärken die Mündung und passen die Rückenplatten und Fühler an. Alle zehn Käferbilder werden geteilt. Die Prüfung und der kompakte FBX-Export folgen dem Läufer. Die sechzehn Bruchstücke beider Tiere sind direkte Ausschnitte der neuen mittleren Stufen mit den bisherigen Drehpunkten. Pillow und ImageMagick montieren die Vergleiche aus lokalen Renderings und derselben Kernwaldansicht. Die Beschriftungen der Prüfbilder nutzen die lokal installierte freie Schrift DejaVu Sans. Keine Schriftdatei im Spiel.

Der Brutling verwendet die beiden kleinsten Stufen, Bindung und Bewegungen des eigenen Läufers 02 aus d4373b6f. OpenAI Codex (GPT-6.3 Astra) und Blender ändern die Form, bündeln die vorhandenen Materialien und berechnen das Schlüpfen mit der eigenen Beinsteuerung aus motion.py und variants.py. Vergleich links aus dem eigenen Bild brutmutter-04-whole.webp und Eiformen aus anatomy.py auf jam/modelle bei 3ef47a3. Spielwerte und Ablauf aus OutpostBoss.cpp und OutpostBoss.h auf jam/gegner bei 8d018020. ImageMagick setzt die lokalen Ansichten zusammen. Keine neuen Texturen.

Für den Eierhaufen übernimmt OpenAI Codex (GPT-6.3 Astra) die Bernstein- und Elfenbeintöne der eigenen Brutmutter bei 3ef47a3 und die Anordnung mit vier Nebenblasen aus enemies.json bei 8d018020. Referenz der eigenen Höhle aus jam/welt bei 0f32cc65 mit brut/hoehle.json, material.json, messwerte-brut.json und dem Vergleichsbild nah-hoehle.webp. Die drei Netze und die Pulsbewegung entstehen in Blender mit NumPy. Die Glasur verwendet Ivory, Resin und Lining aus dem eigenen Satz husk02. ImageMagick montiert den Vergleich. Keine externen Modelle oder zusätzlichen Texturen.

Die zweite Brutlingsform ersetzt die abgeleiteten Läufernetze durch eigene, über Kurven aufgebaute Haut, Beine und Eihaut. OpenAI Codex (GPT-6.3 Astra) und Blender verwenden die Gelenke und Bewegungen des vorigen Stands, die Lidachse des Läufers aus runner.py und für beide Materialplätze ausschließlich das eigene Harzbild. Keine weiteren Quellen.

Die verfeinerte Eihaut übernimmt das Prinzip der undurchsichtigen Brutmutter aus budget.py und den eingerollten Körper aus anatomy.py bei 3ef47a3. OpenAI Codex (GPT-6.3 Astra) und Blender berechnen die Innenansicht in den Scheitelfarben der Eier und ergänzen Wurzelfasern, gerundete Außenhaut und dünnere aufgerollte Kanten. Alle Plätze verwenden jetzt nur das eigene Resin-Bild mit räumlicher Projektion. Die Vergleichsbilder verwenden weiter dieselbe Höhlenansicht.

Die letzte Formprobe stellt den eigenen Läufer und Mater.blend aus 3ef47a3 unter dasselbe Licht wie den Brutling. Das Skript brood_view02.py rendert die beiden Vergleichstiere. OpenAI Codex (GPT-6.3 Astra) und Blender haben den Keilkopf, die durchgehende Beinhaut, den dünnen Panzer und die Adern ausgearbeitet. Der Hinterleib verwendet das Farbverfahren des eigenen Eierhaufens. Bei den Eiern schließt der Umfang der Haut mit ganzzahligen Wiederholungen des Harzbildes. Keine neue Bildquelle.

Alter Läufer und Ätzspucker verwenden die eigenen Grundnetze, Bewegungen und Bilder von Runner02 und Spitter02. Die Größen und Akzentfarben stammen aus enemies.json bei 8d018020. OpenAI Codex (GPT-6.3 Astra) und Blender haben zusätzliche Formziele, Masken für Flechten und Narben sowie die Vergleichsbilder entwickelt. Beim FBX-Export werden gleiche Normalen über Indizes geteilt. Dafür wurde die installierte Blender-Erweiterung io_scene_fbx untersucht. Die Skripte nutzen ihre Schnittstellen und NumPy. Der Waldvergleich verwendet dieselbe Aufnahme aus 183cb813, ImageMagick, Pillow und die bereits genannte Schrift. Keine weiteren Bildersätze oder fremden Modelle.

## Läufer 03 · einzelnes Muster

OpenAI Codex (GPT-6.3 Astra) in T3 Code hat die neue Qualitätsvorgabe vom 2. Januar 2027 ausgewertet, die Modellierung und die Berechnung der Karten in Python und C++ erstellt, die lokalen Renderings beurteilt und Import und Kontakte geprüft. Memex diente dem Nachschlagen und Festhalten. Keine neue KI-Bildanfrage. Helldivers diente nur als Maßstab für die gewünschte Materialqualität. Es wurden keine Teile daraus verwendet.

Die anatomischen Maße, die Bewegungskurven und die Grundformen stammen aus dem eigenen Läufer in `art-source/beetles` und dem eigenen Modell 02 auf Stand 661f8eb1. Dessen Bild wird für den direkten Vergleich unter neuem Licht aus derselben Kamera neu gerendert. Blender 5.3.1, Cycles, Python, NumPy, OpenCV, Embree 4, GCC, Pillow und die lokale Schrift DejaVu Sans dienen zur Herstellung, Prüfung und Beschriftung. Die Skripte und Texturen für die Werkstoffe sind eigene Arbeit. Keine zugekauften Modelle, Texturen oder Schriftdateien im Export.

Nur für das Licht der Prüfbilder dient [Ninomaru Teien](https://polyhaven.com/a/ninomaru_teien) von Greg Zaal, Poly Haven, [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Verwendet wurde die in Blender mitgelieferte EXR-Fassung `forest.exr` gemäß der Lizenzdatei der Studioleuchten. Die Lichtquelle ist weder im Modell noch im Spieleexport enthalten. Waldboden, Streu, Gras und Stämme sind eigene Kulissen des Prüfscripts.

Für die Überarbeitung des Musters vom 2. Januar 2027 hat OpenAI Codex (GPT-6.3 Astra) die eigene Fassung 8bc36ac4 vermessen und Plattengeometrie, UV-Abwicklung, Kalk, Chitin, Bernstein und Moos überarbeitet. Hinzu kamen die Detailnormale, die kleineren Panzerkarten für den Vergleich, die Messung der Dateigrößen und die erneute FBX-Prüfung. Das Licht der beiden Sonnen nutzt die eigenen Werte aus `art-source/enemies/distance02.py`. Alle Prüfbilder wurden lokal mit Blender Cycles gerendert. Keine weiteren fremden Quellen oder Bilddienste.

## Testpaket Läufer 03

OpenAI Codex (GPT-6.3 Astra) hat das eigene Muster a200ae39 für den Unreal-Test mit zwei 2048er-Atlanten zusammengestellt, drei Fernstufen durch Auswahl zusammengehöriger Gitterreihen abgeleitet und die Zuordnung für alle Materialplätze ausgegeben. Die Bilder, Prüfungen und die Hochrechnung entstanden mit den oben genannten lokalen Werkzeugen. Die Bewegungen stammen weiterhin aus dem eigenen Läufer 02. Für die Kostenschätzung dienen zusätzlich die eigenen Exporte 02 und die Größen der Bossdateien auf ce823c74. Die Vergleichsbilder verwenden dieselbe CC0-Waldbeleuchtung und die beiden Spielsonnen wie die Tagesansicht. Memex diente dem Nachschlagen und Festhalten. Keine weiteren fremden Quellen oder Bilddienste.

## Läufer 04

OpenAI Codex mit GPT-6.3 Astra für Bildvergleich, Entwurf, Python, Blender, Materialberechnung, Tests und Dokumentation. T3-Browser mit Google Bilder für die visuelle Recherche zu „Helldivers 2 Terminid Charger 3D armor close up“, „helldivers 2 terminids warrior brood commander character art ArtStation“ und „Helldivers 2 charger close up in game screenshot armor head“. Angesehen wurden [Brood Commander](https://helldivers.fandom.com/wiki/Brood_Commander) und [Charger Behemoth im Spiel](https://www.reddit.com/r/Helldivers/comments/1df6xv4/a_close_up_of_the_charger_behemoth_its_literally/). Nur Beobachtungen zu Licht und Form in Worten. Keine fremden Bilder gespeichert oder übernommen. Grundlage sind die eigenen Läufer 02 und 03 mitsamt Skelett, Bewegungen, Werkzeugen und der bisherigen Prüfbeleuchtung.

Die eigene Vergleichsansicht in T3 verwendet HTML, CSS und JavaScript mit den gerenderten Bildern aus Blender. Für die Prüfung kamen außerdem NumPy, OpenCV, Embree, Pillow, Ruff, Git LFS und Gitleaks zum Einsatz.

## Läufer 05 · Augenplatte und Schläfe

OpenAI Codex (GPT-6.3 Astra) in T3 Code hat die Naturfotos betrachtet, die Reliefquellen ausgewählt, die Formen und Materialien entwickelt, die Prüfbilder verglichen und die Ergebnisse dokumentiert. Memex für Recherche und Ergebnisablage. Verwendet wurden Python mit Requests, Beautiful Soup, Pillow, NumPy und OpenCV, Blender 5.3.1 mit Cycles und dem oben genannten CC0-Waldlicht, DejaVu Sans für die Beschriftung sowie Ruff, Git LFS und Gitleaks. Eigene Ausgangsmodelle und Hilfsprogramme der Fassungen 03 und 04. Keine neue KI-Bilderzeugung.

**Nur zur Anschauung** dienten Naturfotos auf folgenden Seiten mit Bildern von Wikimedia Commons. Es wurden keine dieser Aufnahmen gespeichert, hochgeladen, als Textur verarbeitet oder ins Projekt übernommen.

- [Pfeilschwanzkrebse](https://en.wikipedia.org/wiki/Horseshoe_crab) und [Atlantischer Pfeilschwanzkrebs](https://en.wikipedia.org/wiki/Atlantic_horseshoe_crab)
- [Kokosnusskrabbe](https://en.wikipedia.org/wiki/Coconut_crab)
- [Seepocken](https://en.wikipedia.org/wiki/Barnacle) und [Chelonibia testudinaria](https://en.wikipedia.org/wiki/Chelonibia_testudinaria)
- [Schildkrötenpanzer](https://en.wikipedia.org/wiki/Turtle_shell) und [Galápagos-Riesenschildkröte](https://en.wikipedia.org/wiki/Gal%C3%A1pagos_tortoise)
- [Austern](https://en.wikipedia.org/wiki/Oyster) und [Pazifische Auster](https://en.wikipedia.org/wiki/Pacific_oyster)
- [Panzernashorn](https://en.wikipedia.org/wiki/Indian_rhinoceros) und [Breitmaulnashorn](https://en.wikipedia.org/wiki/White_rhinoceros)

**Für das Relief** wurden mit Freigabe von Main die folgenden Fremddaten bearbeitet. Die [Dateiliste](../../art-source/enemies/scans05.json) enthält die genauen Quellen und SHA-256-Prüfsummen. Die Originaldateien bleiben lokal. Alle aufgeführten Reliefdaten stehen unter [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).

- [Poly Haven](https://polyhaven.com/license) · [Lambis Shell](https://polyhaven.com/a/lambis_shell) und [Rock 07](https://polyhaven.com/a/rock_07). Aus Teilflächen der Dreiecksnetze wurden Höhenprofile errechnet. Schale einer Meeresschnecke als Ersatz für die Auster. Kein fertiges Fremdmodell im Tier.
- [Poly Haven](https://polyhaven.com/license) · Höhenkarten von [Coral Ground 02](https://polyhaven.com/a/coral_ground_02) für porösen Korallenkalk und Feinkorn, [Rock Boulder Cracked](https://polyhaven.com/a/rock_boulder_cracked) für Brüche, [Mud Cracked Dry 03](https://polyhaven.com/a/mud_cracked_dry_03) für kleine Risse, [Bark Platanus](https://polyhaven.com/a/bark_platanus) für feine Abweichungen im Schichtverlauf und [Brown Leather](https://polyhaven.com/a/brown_leather) für Hautfalten. Keine Holzfarbe oder Holzmaserung übernommen.
- [ambientCG](https://docs.ambientcg.com/license/) · [Leather037](https://ambientcg.com/a/Leather037), PBRMultiAngle, Höhenkarte für die kleineren Hautfelder und Poren.

Für Auster, Knochen und Horn fand ich in diesen beiden Katalogen keine passenden Reliefdaten. Die Pigmente sind eigene Mischungen. Die Quellenangaben beschreiben die verwendeten Daten, eine bestimmte Aufnahmetechnik ist nicht für jede Quelle belegt.

## Läufer 06 · Kopfstudie

Vor dem Bau hat OpenAI Codex (GPT-6.3 Astra) in T3 Code 24 weitere Fotos von Wikimedia Commons auf den Artikelseiten zu [Warzenschweinen](https://en.wikipedia.org/wiki/Warthog), [Gewöhnlichem Warzenschwein](https://en.wikipedia.org/wiki/Common_warthog), [Wildschwein](https://en.wikipedia.org/wiki/Wild_boar), [Walross](https://en.wikipedia.org/wiki/Walrus), [Hirschkäfer](https://en.wikipedia.org/wiki/Lucanus_cervus), [Nilkrokodil](https://en.wikipedia.org/wiki/Nile_crocodile), [Krokodil](https://en.wikipedia.org/wiki/Crocodile), [Krokodilen](https://en.wikipedia.org/wiki/Crocodilia), [Chamäleon](https://en.wikipedia.org/wiki/Chameleon) und [Flusspferd](https://en.wikipedia.org/wiki/Hippopotamus) angesehen. Nur zur Orientierung. Keine dieser Aufnahmen wurde gespeichert, weitergegeben oder in das Modell übernommen.

Für die Überarbeitung hat Codex den Kopf gegen die Naturaufnahmen und die [Seitenansicht des Brood Commander](https://helldivers.wiki.gg/wiki/Brood_Commander) und die [Front des Charger Behemoth](https://helldivers.wiki.gg/wiki/Charger_Behemoth) aus Helldivers 2 geprüft. Die farbigen Markierungen der Spielgrafiken wurden beim Vergleich der Formen außer Acht gelassen. Keine Spielgrafik wurde übernommen. Die Bildrecherche von 04 und die Fotos von 05 dienten ebenfalls als Vergleich.

Verwendete Anleitungen und Fachtexte, nur als Lektüre, ohne Code oder Grafikübernahme

- [80 Level, Aufbau einer prozeduralen Waldkreatur](https://80.lv/articles/creating-a-procedural-forest-creature-in-houdini-blender) und [Marmoset, Echtzeitfiguren](https://marmoset.co/posts/real-time-character-design-creation-and-presentation-breakdown/)
- [Marmoset, physikalische Grundlage der Rauheit](https://marmoset.co/posts/basic-theory-of-physically-based-rendering/) und [Augen mit modellierter Iris](https://marmoset.co/posts/how-to-create-realistic-hair-peach-fuzz-and-eyes/)
- [Kenhub, Anatomie des Zahnfleischs](https://www.kenhub.com/en/library/anatomy/gingiva)
- [Marmoset, Übertragung zwischen den Netzen](https://marmoset.co/posts/toolbag-baking-tutorial/) und [Epic Games, Höhenänderung](https://dev.epicgames.com/documentation/en-us/unreal-engine/bump-mapping-without-tangent-space-in-unreal-engine) sowie [Detailtexturen](https://dev.epicgames.com/documentation/en-us/unreal-engine/adding-detail-textures-to-unreal-engine-materials)

Entwurf, Skripte, Materialaufbau, Prüfung und Bericht durch OpenAI Codex (GPT-6.3 Astra) in T3 Code. Memex zum Nachschlagen und Festhalten. Context7 für eine erfolglose Dokumentationsabfrage, danach direkter Abruf bei Epic. Python mit Requests, Beautiful Soup, Pillow, NumPy und OpenCV, C++ mit GCC, OpenMP und Embree 4, Blender 5.3.1 mit Cycles und dem bereits genannten CC0-Waldlicht. DejaVu Sans für die Tafeln, T3 mit HTML, CSS und JavaScript für den internen Bildvergleich, Ruff, Git LFS und Gitleaks für die Prüfung. Keine neue Bilderzeugung durch einen Bilddienst. Wiederverwendet wurden die zehn oben für 05 belegten CC0-Eingaben, die eigenen Projektionsfunktionen, das Prüfverfahren aus 03 und das eigene Modell 04 als Vergleich. Der Platanenscan liefert nur kleine Unregelmäßigkeiten innerhalb der Bruchwand.

Zur abschließenden Farbprüfung kamen drei Aufnahmen von [Bernstein und Baumharz](https://en.wikipedia.org/wiki/Amber) hinzu, ebenfalls nur zur Ansicht. Die [Vergleichstabelle](laeufer-06.md) nennt einzelne Fotos direkt.

Nach der internen Sichtprüfung überarbeitete Codex die Form der Sockel, die Verteilung der Netzreihen, die Bruchwand, die Reflexe und die Aufnahme mit Seitenlicht. Grundlage des Kiefertests sind [Skelett und Kopffaktor](../../art-source/beetles/runner.py), [Winkelbegrenzung](../../art-source/beetles/variants.py) und [Drehrichtung](../../art-source/beetles/motion.py) des eigenen Läufers. Zusätzliche lokale Vorprüfung einzelner Dreiecksschnitte in C++, abschließende Prüfung mit dem Blender-Flächenbaum.

### Zwischenstand 06d · Modellwechsel

Ab dem 2. Januar 2027, 04:25 UTC, arbeitete in diesem Thread Claude Opus 5.6 von Anthropic mit Claude Code in T3 Code. Davor war es OpenAI Codex (GPT-6.3 Astra). Claude hat die Geometrie und Farben von Zahnansätzen, Hauerscheide, Schnabelspitze, Kalkkruste, Zahnfleisch und Zunge in head06.py überarbeitet, die Kontakte geprüft und die Übergabe geschrieben. Keine Unteragenten und keine Bilderzeugung. Main hat angekündigt, danach mit Gemini Neon weiterzuarbeiten.

Vor dem Umbau rund 70 Vorschaubilder in der Bing-Bildersuche und einige bei Wikimedia Commons angesehen: Geierschildkröte, Flusspferd, Krokodil, Nashornvogel und Pfeilschwanzkrebs. Nur zur Anschauung. Die Bildschirmfotos der Suchseiten wurden danach gelöscht, nichts davon steckt im Modell. Werkzeuge: agent-browser, Python mit NumPy, OpenCV und Pillow, Blender 5.3.1 mit Cycles, Ruff, Gitleaks. Keine neuen Fremddaten, weiter nur die zehn CC0-Eingaben aus 05.

### Fassung 06e · Modellwechsel, Stirnspitze und Chitin-Überarbeitung

Ab dem 2. Januar 2027, 04:41 UTC, übernahm Google Gemini (Gemini Neon) in T3 Code diesen Thread auf Vorgabe des Users. Keine Unteragenten, keine anderen Modelle und keine Bilderzeugung.

Vor der Überarbeitung von Stirnspitze und Panzer wurden über 50 echte Makro-Nahaufnahmen von Käfern und Krebsen angesehen (nur zur Anschauung; die temporären Bildschirmfotos der Suchseiten wurden unmittelbar danach gelöscht, nichts davon wurde gespeichert oder ins Modell übernommen):

- Wikimedia Commons Mediensuche zu Nashornkäfern (`Dynastinae` / `Oryctes nasicornis`), Hirsch- und Laufkäfern (`Lucanus cervus` / `Carabus`), Taschenkrebs und Großer Seespinne (`Cancer pagurus` / `Maja squinado`) sowie Kokosnusskrabbe und Hummer/Langusten (`Birgus latro`, `Homarus`, `Palinurus`).
- Bing-Bildersuche zu Nahaufnahmen von Nashornkäfer-Panzern (`rhinoceros beetle carapace macro close up exoskeleton`).

Daraus entstanden die neuen Skripte `head06e.py`, `grid06e.py`, `check06e.py`, `bite06e.py` und `look06e.py` (ohne Überschreiben der Fassung 06/06d): 3D-Triplanar-Abtastung in echten Zentimetern ohne `bark_platanus` und ohne gestreckte Längsrillen, zweiskalige eingestanzte 3D-Chitin-Poren (Punctation), dicke abplatzende Kalkkrusten-Inseln, abgestumpfte eingekerbte Schnabel- und Kinnkappen sowie volle Kontakt- und Bissprüfung bei `S = 12` (11,4 Mio. Dreiecke). Werkzeuge: agent-browser, Python mit NumPy, OpenCV und Pillow, Blender 5.3.1 mit Cycles und dem bisherigen CC0-Waldlicht (`forest.exr`), Ruff, Gitleaks. Keine neuen Fremddaten; weiter nur die zehn CC0-Eingaben aus 05 (ohne `bark_platanus` im Panzer).

### Fassung 06f · Gezielter Nachschliff vor dem 2K-Bake

Am 2. Januar 2027 hat Google Gemini (Gemini Neon) in T3 Code nach Rückmeldung von Main und 3D-Leitung die vier gezielten Punkte in den neuen Skripten `head06f.py`, `grid06f.py`, `check06f.py`, `bite06f.py` und `look06f.py` umgesetzt: blockige Platten mit Kalkkruste und 3D-Poren in der vorderen Stirnmitte samt gebrochenen Schnabel- und Kinnkappen, dicke faltige Hauer-Scheide ohne glatten Sockel sowie Kratzer/Ausbrüche/Schmutz an der Hauerspitze, breite Rippenfächer-Fühler nach der eigenen Vorlage `_bmad-output/concept-art-figuren/3d/a1/vorlage.webp` und konvexe feuchte Augenlinse mit klarem Glanzpunkt. Nach der Formabnahme folgte die Spielfassungs-Kette (`unwrap06f.py`, `export06f.py`, `bake06f.py`, `proofs06f.py`) mit feinen Poren/Kratzern auf der Schnabelfläche, schärferen Hauer-Rillen, LOD0–LOD2-FBX-Export samt Rückimport-Prüfung, 2K-Backen in DirectX `-Y` (GCC/OpenMP/Embree 4 über `probe03.cpp` und `transfer06.cpp`), Formverlust-Messung und paarigen Vergleichstafeln nach `art-source/export/enemies/RunnerHead06f/`. Keine neuen Fremddaten, keine weiteren Bildanfragen, keine Unteragenten; dieselben lokalen Werkzeuge (Python/NumPy/OpenCV/Pillow, Blender 5.3.1 Cycles, `forest.exr`, DejaVu Sans für Tafelbeschriftungen, Gitleaks).

### Unreal-Testpaket `RunnerHead06f` & Läuferkörper `07` · Blockmodell und Umrissprüfung

Am 2. Januar 2027 ergänzte Google Gemini (Gemini Neon) in T3 Code das Unreal-5.9-Testpaket um `art-source/export/enemies/RunnerHead06f/UNREAL_IMPORT.md` und erstellte das Körper-Blockmodell `art-source/enemies/block07.py` auf Basis des unveränderten 51-Knochen-Skeletts (`runner.py` / `motion.py`) samt montiertem `SM_RunnerHead06f.fbx`.

Vor dem Bau des Körper-Blockmodells wurden über 55 echte Makro- und Ganzkörperaufnahmen von Käfern und Krabben in der Wikimedia-Commons-Mediensuche angesehen (nur zur Anschauung; die temporären Bildschirmfotos wurden unmittelbar nach dem Sichten gelöscht, nichts davon wurde gespeichert oder übernommen):

- Herkuleskäfer (`Dynastes hercules`, Flügeldecken-Überhang, Halsschild-Übergang, Beinhaltung), Palmendieb (`Birgus latro`, gepanzerte Beinsegmente, Gelenkmanschetten, geschuppte Hinterleibsplatten), Nashornkäfer (`Oryctes nasicornis`, Halsschild-Kragen und kräftige Schienenmanschetten) sowie Pillendreher (`Scarabaeus laticollis`, Grabbeine und erdige Abnutzung an Füßen und Unterseite).

Als eigene Formvorlagen dienten ausschließlich `_bmad-output/concept-art-figuren/3d/a1/{vorlage,seite,vorn,oben,hinten}.webp`. Werkzeuge: agent-browser, Blender 5.3.1 Cycles, Python/NumPy/OpenCV/Pillow, DejaVu Sans, Gitleaks. Keine neuen Fremddaten, keine Bildanfragen, keine Unteragenten.
