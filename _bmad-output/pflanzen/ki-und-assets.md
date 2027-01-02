# Pflanzen · 1. Januar 2027

OpenAI Codex (GPT-6.3-Astra) entwickelte aus den projektinternen Pflanzenzeichnungen die Formen, Oberflächen, Python-Skripte, Blender-Modelle, Prüfbilder und Exportprüfungen. Blender 5.3.1 und Python berechnen die Geometrie und Bilder lokal. Keine neuen Bildanfragen, fremden Modelle oder fremden Texturen. Herkunft der internen Bildvorlagen siehe [Weltentwurf](../concept-art-welt/3d/README.md).

Als weitere interne Formvorlage diente das [Artenblatt](../concept-art-welt/3d/arten/README.md) mit dort dokumentierter GPT-Image-Nutzung. Codex entwickelte zusätzlich den Bauteilkatalog, Zusammenbau, Messungen, Maßfigur, Abendlicht und Sumpfprobe. Die Beschriftung der Übersicht wurde mit Pillow und GNU FreeSans Bold gesetzt (GNU FreeFont, GPL mit Font-Ausnahme, https://www.gnu.org/software/freefont/). Keine Schriftdatei im Projekt.

## Fototexturen für die Nahstufe, 01.01.2027

Alle vier Dateien von Poly Haven, [Lizenzangabe](https://polyhaven.com/license), [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/). Die über die offizielle API ermittelten Originaldateien wurden anhand der veröffentlichten Prüfsummen kontrolliert. Ablage unter art-source/plants/photos als PNG ohne Metadaten mit identischem Basisnamen. Nur bearbeitete Ausschnitte fließen ins Spiel ein.

| Original | Urheber laut Poly Haven | Verwendung und Änderungen |
|---|---|---|
| [Bark Willow, bark_willow_diff_1k.jpg](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/bark_willow/bark_willow_diff_1k.jpg) | Dimitrios Savva (Foto), Dario Barresi (Bearbeitung) | Helligkeitskontrast erhöht, in Braun und Ocker getönt, mit längs laufenden Fasern überlagert |
| [Bark Willow, bark_willow_disp_1k.jpg](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/bark_willow/bark_willow_disp_1k.jpg) | Dimitrios Savva (Foto), Dario Barresi (Bearbeitung) | Höhenverlauf mit Rissen kombiniert, im Alphakanal des Farbbilds |
| [Forest Floor, forest_floor_diff_1k.jpg](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/forest_floor/forest_floor_diff_1k.jpg) | eye-candy.xyz | Erdmaterial im Prüfgelände, entsättigt und dunkel getönt |
| [Rock Face 03, rock_face_03_diff_1k.jpg](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/rock_face_03/rock_face_03_diff_1k.jpg) | Dario Barresi (Foto), Rico Cilliers (Bearbeitung) | Grauviolett getönte Bruchflächen für Steine, Kontrast von Kanten erhöht |

Codex entwarf die feinere Geometrie, bereitete die Bilddaten mit Python und ImageMagick auf und verglich die Renderings mit den internen Vorlagen. Kein neuer Bilderzeugungsdienst.

## Bodenschicht und Sumpfprobe

Codex und Blender erzeugten Rosette, Kriechwurzel, Funkenmoos, Schieferbruch, Ried und Uferranke sowie Gelände, Himmel, Nebel, Wasser und Dachkante. Der Schlamm verwendet das oben genannte Waldbodenfoto mit höhenabhängiger Färbung und Nässe. Das Vergleichsblatt enthält die interne Vorlage [17 Sumpfland](../concept-art-welt/17-sumpfland.webp). Keine weiteren externen Quellen.

## Baumsturz A1

Codex und Blender erstellten den Baumsturz nach der internen Teileliste ohne zusätzliche Bildvorlage. Krone, Stammgelenke, Rinde und Boden verwenden den Pflanzenbaukasten und die bereits genannten Fotos. Keine weiteren Fremdassets.

## Dunkle Baumschicht

Codex entwickelte mit Python und Blender die Familien 08, 02 und 09 anhand des internen Artenblatts und die zweite Bepflanzung der Sumpfprobe. Die drei alten Ansichten stammen aus der ersten dichten Bepflanzung dieses Projekts. Für die Blätter, Wurzeln, Steine und den Waldboden werden dieselbe selbst erzeugte Farbtafel und die oben genannten Fotos genutzt. Keine weiteren Fremdassets oder Bildanfragen.

## Goldschirme und vier Artengruppen

Codex überarbeitete mit Python und Blender 5.3.1 die Bepflanzung, die Windtreppe und die 15 übrigen Formen des internen Artenblatts. Die Vergleichsbilder zeigen links die vorherige dunkle Waldschicht aus dem eigenen Stand 5eee28e. Die neuen Formen verwenden die vorhandene Farbtafel mit denselben oben genannten Fotos. Keine zusätzlichen Fremdmodelle, Fotos oder Bildanfragen.

## Luft

Codex, Python und Blender 5.3.1 erstellten die drei Flugobjekte und das Standbild nach dem internen Bewegungsblatt. Die Werte für Niagara sind eigene Vorschläge. Nur die bestehende Farbtafel wird genutzt.

## Toter Baum

Codex, Blender und Python entwickelten das südliche Wahrzeichen aus der eigenen Sumpfvorlage und dem Kartenplan. Alle Rindenflächen nutzen die vorhandene Farbtafel. Keine weiteren Fremdassets.

## Schwebesaat

Codex entwarf und animierte mit Python und Blender 5.3.1 eine frei schwebende Pflanze aus den eigenen Fächermembranen. Die Flugprobe verwendet das eigene Sumpfbild und die drei eigenen Kleinteile. OpenCV kombiniert die gerenderten Bilder, FFmpeg erzeugt das stumme Video. Keine neuen Fremdassets.
Die zweite Fassung des Wahrzeichens, die Prüfungen der Astansätze und der Blick vom Dach entstanden mit Codex, Python und Blender. Alle Oberflächen und Kulissen stammen aus dem bisherigen Projekt.

## Wuchsformen, A1 und Kern

Codex, Python und Blender 5.3.1 erzeugten die zusätzlichen Bauanleitungen, die zweite Fassung des Baumsturzes und die Platzierungen. Die Umrisse beruhen auf den projizierten Dreiecken der eigenen Modelle. OpenCV und Pillow zeichnen das Blatt mit der bereits genannten Schrift. Die Freiräume stammen aus den internen Weltständen 15b7825 und 4d4564a sowie dem Kartenplan. Keine neuen Fremdassets.

## Zweite Lichtprobe für den Südblick

Codex erstellte mit Blender, Python und NumPy die Wolken, die Verteilung des Dunstes und die verwitterte Brüstung für die [Abendprobe](bilder/Abendprobe.webp). Die vorhandenen Pflanzen wurden für die Ansicht neu verteilt und geneigt. Keine neuen fremden Inhalte. Die Bildprobe ist unabhängig von der Platzierung im Spiel. Für die Wiederholung der Dachansicht zusätzlich zu `land roof` das Argument `dusk` angeben.

## Nahmodelle und Brüstung

OpenAI Codex (GPT-6.3-Astra) entwickelte mit Python und Blender 5.3.1 die aufgeteilten Blattfächer, neue Verzweigungen und Hüllen, den zusätzlichen Bewuchs und den Vergleichsaufbau. Die Baumstudie übernimmt die eigenen Stämme, Wurzeln, die oben dokumentierte gemeinsame Oberflächenkarte und die beiden fernen Detailstufen. Für die Brüstung entstanden zwei Platten, eine Leuchte und die Metalloberflächen rein rechnerisch in Blender. Keine neuen fremden Modelle, Texturen oder Bildanfragen. Die Brüstung ist ein Entwurf für den Dachvergleich und gehört nicht zur exportierten Spielwelt.

## Uferstudie vom 1. Januar 2027

OpenAI Codex (GPT-6.3-Astra) entwickelte die Skripte und wählte die folgenden freien Quellen aus. Die Bearbeitung und die Vergleiche erfolgten lokal mit Blender 5.3.1, Cycles, Python, NumPy und Pillow. Kein externer Bildgenerator. Die beiden Bildtafeln verwenden GNU FreeSans Bold wie oben. Eigene Vorarbeiten sind die beiden Baumformen aus Nahmodelle.blend, die älteren Teile für das Vergleichsbild und der Entwurf des Sumpfes. Neu berechnet sind Blattadern, Struktur, Durchleuchtung, Fraßstellen, die Verteilung von Feuchtigkeit und Moos, der Uferverlauf, Binsen, Schwimmpflanzen und Beleuchtung.

Alle nachstehenden Inhalte wurden am 01.01.2027 abgerufen. Ablage der bearbeiteten Daten in [Ufer.blend](../../art-source/plants/shore/Ufer.blend). Die Modellnamen und die Namen der eingebetteten Bilder beginnen mit der jeweiligen Quellenkennung. Die unbearbeiteten Archive und Vorschaubilder sind nicht Teil des Projekts. Für die spätere Nennung im Spiel und bei der Einreichung diese Liste übernehmen.

Die Dateien von [Poly Haven](https://polyhaven.com/license) stehen unter [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Die glTF-Modelle mit 1K-Bildern und die Oberflächen stammen aus der offiziellen Datei-API. Vor der Bearbeitung wurden die Dateien gegen die angegebenen Prüfsummen geprüft. Verwendet wurden je nach Teil Farbe, Normalen, Rauheit, Höhe und Blattausschnitt. Die Oberflächen wurden neu gespeichert, teils verkleinert und im Material angepasst.

| Quelle | Urheber laut Anbieter | Änderung und Einsatz |
|---|---|---|
| [tree_stump_01](https://polyhaven.com/a/tree_stump_01) | Rob Tuytel | Vereinfachter, gestreckter, schräg gewachsener Stumpf mit Moos am Wasserrand |
| [root_cluster_01](https://polyhaven.com/a/root_cluster_01) | Jenelle van Heerden und Rico Cilliers | Vereinfachte, verformte Wurzelstöcke am Fuß beider Bäume |
| [single_root](https://polyhaven.com/a/single_root) | Jenelle van Heerden | Gebogene Einzelwurzel für Ufer und hängende Ausläufer |
| [bark_debris_01](https://polyhaven.com/a/bark_debris_01) | Greg Zaal und Jenelle van Heerden | Drei vereinfachte Rindenstücke für Boden und Stamm |
| [rock_moss_set_01](https://polyhaven.com/a/rock_moss_set_01) | Kless Gyzen | Vier vereinfachte Steine mit wechselnder Neigung und Feuchte |
| [moss_01](https://polyhaven.com/a/moss_01) | Rob Tuytel | Drei kleine Moosteile für Stumpf und Boden |
| [fern_02](https://polyhaven.com/a/fern_02) | Rob Tuytel und Rico Cilliers | Drei gestreckte und gekrümmte Farne, kühlere Blattfarbe |
| [bark_willow](https://polyhaven.com/a/bark_willow) | Dimitrios Savva und Dario Barresi | 2K-Rinde auf den Stämmen mit zweiter feiner Reliefgröße |
| [forest_floor](https://polyhaven.com/a/forest_floor) | eye-candy.xyz | Gekachelter Waldboden in 1K, an der Wasserkante nasser und dunkler |

[Ground037 von ambientCG](https://ambientcg.com/a/Ground037), Lennart Demes, [CC0 1.0 laut Anbieter](https://docs.ambientcg.com/license/). Aus dem 1K-JPG-Archiv wird die grüne Bodenschicht an nach oben gerichteten Stellen eingeblendet. Die neu gespeicherten Bilder tragen das Präfix moss_. Die Archivprüfsumme ist in [prepare.py](../../art-source/plants/shore/prepare.py) hinterlegt.

### Korrektur des Hohlstamms

Codex hat den Bildausschnitt des Nutzers mit der Uferprobe verglichen und mit Python in Blender 5.3.1 Stammgabel, Wurzeln, Fernkrone und Kollisionsformen neu aufgebaut. Der Vergleich zeigt zwei eigene Blender-Aufnahmen. Die Uferprobe nutzt die oben dokumentierten Oberflächen und Pflanzen weiter. Es kamen keine fremden Daten hinzu.

### Wechselbare Wurzeln und Pilze

Codex hat mit Python und Blender 5.3.1 drei eigene Wurzelformen für denselben Hohlstamm gebaut, die selbst erstellte Pilzkappe aus pond.py als Einzelteil angepasst und ihre Verteilung auf der Rinde programmiert. Die kleinen Farne und die Oberflächen stammen aus den oben aufgeführten Quellen. Keine zusätzlichen Fremddaten. Die Vergleichsbilder sind eigene Blender-Aufnahmen.

### Rinde, Wurzeln und Pilzoberflächen

Codex hat in Blender und Python die Holzform, Wurzeln und Pilzkappen überarbeitet und die Ansatzpunkte geprüft. Die beiden Pilzbilder entstanden mit NumPy und Pillow aus selbst erstellten Mustern. Die drei Rindenbilder sind neue Ableitungen der oben aufgeführten CC0-Weidenrinde von Poly Haven. Keine neuen fremden Modelle oder Bilder. Die Nahaufnahmen stammen aus Blender. Context7 diente zum Nachschlagen der offiziellen Unreal-Dokumentation zur automatischen Platzierung.

### Wuchsrichtung und gemeinsame Wurzelansätze

Codex hat mit Python und Blender 5.3.1 die Wurzelansätze, Aststümpfe, Narbe und die zweite UV-Schicht erstellt. Die Rindenbilder verbinden eigene Muster aus NumPy und Pillow mit der bereits dokumentierten CC0-Weidenrinde. Die Bilder des Florida Museum, des National Park Service und von Wild South Florida dienten nur zum Anschauen. Keine Fotos daraus im Projekt, keine Texturen oder Modelle daraus abgeleitet. Context7 und die Dokumentation von Epic dienten der Einschätzung des Pflanzeneditors.

### Krone des Hohlstamms

Codex hat mit Python und Blender 5.3.1 drei Astgabeln, drei Blattbüschel mit jeweils drei Blattformen und drei Anordnungen gebaut. Das Farbbild für Zweige und Blätter entstand mit NumPy und Pillow aus eigenen Mustern. Die Ansichten stammen aus der beschriebenen Uferprobe. Keine weiteren fremden Bilder oder Modelle.

### Hohlstamm im Waldtest

Codex hat mit Python und Blender 5.3.1 die Wurzeln für große Entfernungen angepasst, die Waldkronen exportiert und die Sicht von unten verglichen. Ein eigener Rasterisierer in C mit NumPy und Pillow erzeugt die Blattgruppen, Rundumansichten und den Vergleich der Detailstufen aus den vorhandenen Modellen. Codex hat die Platzierung und das HLSL-Beispiel für die Bildwahl erstellt. glslangValidator prüfte das Beispiel außerhalb von Unreal. Das Farbbild der Äste verwendet die oben dokumentierte CC0-Weidenrinde von Poly Haven in verkleinerter Form. Keine neuen fremden Daten.

### Drei Pilze und drei Aufsitzer der Alienwelt

Codex hat mit Python und Blender 5.3.1 die sechs Organismen geformt, ihre vier Detailstufen erzeugt, Ansatzstellen für die Baumfamilien berechnet und die Modelle in Blender geprüft und gerendert. T_Aufsitzer und T_Borke sind eigene Muster aus NumPy und Pillow. Der Baumgarten verwendet die vorhandenen Bauteile sowie T_Wetland und die bereits dokumentierten Ableitungen der CC0-Weidenrinde von Poly Haven. Die Uferbilder nutzen die zuvor aufgeführten Uferquellen weiter. Keine zusätzlichen Fremddaten.

### Baumkronen im Baumgarten

Codex hat mit Python und Blender 5.3.1 die acht modularen Kronenteile mit je zwei Wuchsformen und vier Detailstufen erzeugt, den Baumgarten neu zusammengesetzt, die FBX geprüft und die Ansichten gerendert. Pillow setzt die Tafeln zusammen. Das bestehende Bild T_Krone enthält die bereits dokumentierte CC0-Weidenrinde von Poly Haven und die selbst erzeugten Blattfarben. Keine neuen Fremddaten.

### Korrekturen am Baumgarten

Codex hat den Schirmbaum mit dem vorhandenen Sumpflandbild verglichen, die Honigfarbe angepasst, die Segelspitzen feiner unterteilt und die Sonnenkieme in Ocker und Bernstein eingefärbt. Blender und Python prüfen die Auflage des Bewuchses und mischen die Rindenrichtungen an den Übergängen. Keine neuen Fremddaten.

### Stamm- und Wurzelbauteile

Codex hat ungünstige Stammansätze untersucht, Holzformen und Wurzelverzweigungen mit Python und Blender 5.3.1 modelliert, die vier Stufen für jede Variante zusammengestellt und die FBX geprüft. Die Ansichten verwenden die bereits aufgeführten Texturen aus dem Baumgarten. Pillow kombiniert die beiden Kamerabilder. Keine neuen fremden Daten.

Für die [Schirmbaumstudie](schirm.md) erstellte OpenAI Codex (GPT-6.3-Astra) die verwachsene Holzform, die beiden Varianten, das Rindenmaterial, die Ansatzsuche und die Exportprüfungen mit Python und Blender 5.3.1. Pillow setzte die Vergleichsbilder nebeneinander. Wiederverwendet wurden die vorhandenen Kronen, Harztropfen, Aufsitzer, die Uferszene und deren bereits dokumentierte CC0-Texturen. Keine neuen Drittinhalte.

OpenAI Codex (GPT-6.3-Astra) entwickelte die [kompakten Holzformen](waldholz.md), die gemeinsame Ansatzsuche und die Distanzwahl mit Python und Blender 5.3.1. Die Vergleichstafeln wurden mit Pillow aus lokalen Renderbildern zusammengesetzt. Das Material nutzt die vorhandene Weidenrinde und Moosdaten. Keine neuen Drittinhalte.

Für die übrigen acht Referenzbäume nutzte OpenAI Codex (GPT-6.3-Astra) die vorhandenen Stammachsen, Baumkronen, Ranken und Aufsitzer. Python und Blender 5.3.1 erzeugten die verbundenen Holzformen, Größenlisten, Detailstufen und Einzelansichten. Pillow setzte die beiden Übersichten zusammen. Der Hohlstamm verwendet die projektinterne Waldkrone. Keine neuen Drittinhalte.

Für den [Waldtest mit fünf Familien](hain.md) entwickelte OpenAI Codex (GPT-6.3-Astra) vier Wuchsvarianten, Materialparameter für zehn Familien, HLSL, die Kartenumstellung, Distanzbilder, Testdaten und Prüfszenen. Blender 5.3.1 und Python erzeugten Geometrie und Kartenbilder, NumPy, Pillow und der projektinterne C-Rasterizer die Fernansichten. Wiederverwendet sind die bestehenden Rinden- und Pflanzendaten, der Hohlstamm-Waldtest, die Ufermaterialien, die Brustwehr und das Wahrzeichen. Die Bilder verwenden zusätzlich prozedurales Gelände. Keine neuen Drittinhalte.

Für die [Sumpfprobe](sumpf.md) entwickelte OpenAI Codex (GPT-6.3-Astra) mit Python, NumPy und Blender 5.3.1 die Flecken, Blattpolster, Verbindungen, Bodenmischung, Licht und Prüfungen. Die Probe nutzt die projektinternen Pflanzen 11–25, Hainbäume, Aufsitzer, Ufermodelle und deren bereits dokumentierte CC0-Texturen. Pillow kombiniert die Renderbilder mit der bestätigten Weltstudie 17-sumpfland.webp. Keine neuen Drittinhalte.

Für den [Kernwald mit Unterholz](kernwald.md) nutzte OpenAI Codex (GPT-6.3-Astra) Python, Blender 5.3.1, NumPy und Pillow zur Überarbeitung von Segeln, Ufer, Weg, Bewuchs, Dunst und Fernformen sowie für die Gruppenlisten, Sichtweitenprüfung und Kamerabilder. Wiederverwendet wurden die Segelstaude aus Detailprobe 11, die vorhandenen Ufer- und Hainmodelle und die Geländedaten einschließlich Wasserrändern aus jam/welt fb0274bf. Keine neuen Drittinhalte.

Für den [Einbau des Kernwalds](einbau-kernwald.md) erstellte OpenAI Codex (GPT-6.3-Astra) mit Python, Blender 5.3.1, NumPy und Pillow die neue Verteilung, Fernformen, Nebeldaten, Vergleichsbilder, Exportprüfung und Materialzuordnung. Der Export verwendet die vorhandenen Hain- und Ufermodelle, die dort dokumentierten CC0-Karten, die Geländehöhen von jam/welt und das Importformat aus jam/bau. Keine neuen Drittinhalte.

Für die [vier Wege und acht neuen Wuchsformen](kernwald.md) verwendete OpenAI Codex (GPT-6.3-Astra) Python, Blender 5.3.1, NumPy und Pillow für Geometrie, Standortwahl, prozedurale Steinoberfläche, Materialzuweisung, Export, Messungen und Vergleichsbilder. Wiederverwendet sind die projektinternen Geländedaten e9b9a5f7 und Wasserumrisse 0f32cc65, der Waldbogen und die Vergleichskamera aus a66cb724, die bearbeitete CC0-Weidenrinde und die bereits dokumentierte CC0-Waldbodenkarte aus dem Ufermodell. Keine neuen Drittinhalte.

Für die zweite Überarbeitung des Kernwalds verwendete OpenAI Codex (GPT-6.3-Astra) Blender 5.3.1, Python, NumPy und Pillow für Grasbüschel, Moospolster, Blätter, Bruchstücke, Fahrspuren, Wasserflächen, Baumgruppen, Moosfäden, Nebel und die Kontrollbilder. Gelände, Pflanzen, Materialien und Vergleichskamera stammen aus den oben genannten Projektständen. Keine neuen Drittinhalte.

Für die Grasinseln, Bodenmischung, bewachsene Fahrbahnmitte, Größenprüfung und Bildvergleiche nutzte OpenAI Codex (GPT-6.3-Astra) Python, Blender 5.3.1, NumPy und Pillow. Grundlage waren die vorhandenen Grasmodelle, Geländemasken, Moos- und Waldbodenkarten, die prozedurale Wegsteinkarte und die Kamerabilder aus 183cb813. Keine neuen Drittinhalte.

Für die [Militärstraßen und Tierpfade](zufahrt.md) nutzte OpenAI Codex (GPT-6.3-Astra) Python, Blender 5.3.1, NumPy, Pillow und FFmpeg für Betonmodule, Lampen, Wegbegleitpflanzen, die Spur mit Wendemanöver, Licht- und Platzierungsprüfung, Standbilder und die stumme Fahrprobe. Wiederverwendet sind Gelände, Tor, Rampe, Landungsobjekte, Vorposten und der sechsrädrige Truck aus jam/welt 668e8f31 samt ihren projektintern dokumentierten Texturen, die eigenen Pflanzen sowie die Stein- und Bodenkarten der bisherigen Wege. Keine neuen Drittinhalte.

Für die Pfad- und Hangvegetation nutzte OpenAI Codex (GPT-6.3-Astra) Blender 5.3.1, Python, NumPy und Pillow für Standortwahl, Abstandsmessung, Export und Bildkontrolle. Wiederverwendet sind die bestehenden Waldpflanzen, darunter die oben dokumentierten Farnmodelle fern_02. Keine neuen Drittinhalte.

Für das [Bodenmaterial](bodenmaterial.md) hat OpenAI Codex (GPT-6.3-Astra) den Blender-Shader mit HLSL, Python, NumPy und Pillow nachgebildet und mit glslangValidator und SPIR-V Tools geprüft. Grundlage sind die zuvor dokumentierten Bodenkarten aus Ufer.blend, die Geländegewichte von jam/welt und T_Wegstein aus dem Wegeprojekt. Keine neuen Drittinhalte.

Für die [Modulprobe](modulprobe.md) testete OpenAI Codex (GPT-6.3-Astra) wiederverwendbare Wegteile in Blender und verglich die Renderbilder mit Python, NumPy und Pillow. Verwendet wurden ausschließlich bestehende Geometrie, Texturen und Kameras des Wegeprojekts. Die getestete Vereinfachung wurde verworfen.

Für die zweite Bodenprobe überarbeitete OpenAI Codex (GPT-6.3-Astra) die Texturkoordinaten und die Moosverteilung beider HLSL-Stufen. Blender, Python, NumPy, Pillow und ImageMagick dienten dem Vergleich von oben und aus Augenhöhe, glslangValidator und SPIR-V Tools der Prüfung der Texturzugriffe. Die Quellen der ersten Bodenprobe bleiben gleich.

OpenAI Codex (GPT-6.3-Astra) hat für die [neuen Oberflächen](zufahrt.md) den Nutzerscreenshot geprüft, die UV-Übernahme und Materialzuweisung überarbeitet und die sechs Karten T_Organe, T_Fahrbahn und T_Wildspur samt DirectX-Normalen prozedural mit Python, NumPy und Pillow erzeugt. Blender diente der Modellierung, dem Export und den Vergleichsaufnahmen, ImageMagick der Bildkontrolle. Die übrigen Modelle und Texturen stammen aus den oben erfassten Quellen. Der Screenshot ging nicht in die Texturen ein.

## Bruchstelle, Einzelprobe vom 2. Januar 2027

OpenAI Codex (GPT-6.3-Astra) hat die Szene, Modelle, Verformungen, Textur- und Materialrezepte, Kameras sowie die Prüfskripte für das [8 × 8 m große Musterstück](bruchstelle.md) erstellt. Verwendet wurden Blender 5.3.1 mit Cycles, Python, NumPy, Pillow, curl und die öffentliche Poly-Haven-API. Die Referenz Helldivers diente als Qualitätsmaßstab. Formen, Markierungen, Bekleidung der Straße und Vegetation wurden für diese Probe entworfen. Bei Tageslicht stammen Wald und Umgebungslicht aus dem Rundumbild. Codex hat für die zweite Fassung den projektinternen Himmel aus `sunset.py` und die Lichtwerte aus `hain/light.py` übernommen, die Horizontkulisse ergänzt und Schalungsbeton, Warnlack, Sackgewebe, Reifenabdrücke, Bruchflächen, Pilze, Flechten und Kapseln überarbeitet.

Alle folgenden Quellen stehen unter [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/), siehe auch [Poly Haven](https://polyhaven.com/license). Die Karten dienen als Ausgangsmaterial für die Höhenfelder, für Farb- und Reliefmischungen und als Materialdetails.

| Quelle | Urheber laut Poly Haven | Einsatz |
|---|---|---|
| [Forest Grove](https://polyhaven.com/a/forest_grove) | Dimitrios Savva und Jarod Guest | HDRI, Licht und Hintergrund |
| [Bark Willow](https://polyhaven.com/a/bark_willow) | Dimitrios Savva und Dario Barresi | Stamm und Brettwurzeln |
| [Concrete Floor Damaged 01](https://polyhaven.com/a/concrete_floor_damaged_01) | Rob Tuytel | Fahrbahndecke |
| [Forest Floor](https://polyhaven.com/a/forest_floor) | eye-candy.xyz | Waldboden |
| [Brown Mud Rocks 01](https://polyhaven.com/a/brown_mud_rocks_01) | Rob Tuytel | Schlamm, Erde an Wurzelballen |
| [Gravel Stones](https://polyhaven.com/a/gravel_stones) | Amal Kumar | Zuschlag und lose Steine |
| [Forest Leaves 03](https://polyhaven.com/a/forest_leaves_03) | Dimitrios Savva und Rob Tuytel | Laub im Boden |
| [Chipped Concrete](https://polyhaven.com/a/chipped_concrete) | Amal Kumar | Abbruchflächen |
| [Rusty Metal 02](https://polyhaven.com/a/rusty_metal_02) | Rob Tuytel | Rippenstahl, Schild und Kabeltrommel |
| [Mossy Rock](https://polyhaven.com/a/mossy_rock) | Rob Tuytel | Flechtenbewuchs |

## Unreal-Messprobe der Bruchstelle

OpenAI Codex (GPT-6.3-Astra) hat mit Blender 5.3.1, dem FBX-Leser von Blender, Cycles, Python, NumPy und Pillow zwei [Testfassungen](bruchstelle-unreal.md), die Materialzuordnung, den Rückimport, Vergleichsbilder und die Größenrechnung erstellt. Modell und Kartensätze stammen aus Revision 02. Für die ergänzenden Oberflächen wurden die oben aufgeführten CC0-Scans und eigene Verfahren verwendet. Die Bildbeschriftung nutzt DejaVu Sans aus dem System unter der [DejaVu-Schriftlizenz](https://dejavu-fonts.github.io/License.html). Die Schriftdatei wird nicht mitgeliefert.

## Bruchstelle 03 und 04 und Nordzufahrt

OpenAI Codex (GPT-6.3-Astra) hat mit Blender 5.3.1, Cycles, Python, NumPy und Pillow die Geometrie, Materialien, Texturkarten, Aufstellung, Kontrollbilder und FBX-Prüfung von [Revision 03](bruchstelle-03.md), [Revision 04](bruchstelle-04.md) und der [Nordzufahrt](nordtor.md) erstellt. Die Fotovorschauen aus Google Bilder dienten dem Formvergleich. Es wurden keine dieser Fotos als Assets übernommen. Die oben genannten CC0-Scans von Poly Haven lieferten die Oberflächen. Der Waldhintergrund Forest Grove wird nur in der Bruchstellenprobe verwendet. Die Nordzufahrt verwendet den projekteigenen Zwei-Sonnen-Himmel, Bühnenlicht, das Höhenfeld und die Bastion mit dem Vorplatz aus dem Weltprojekt, die Mastgeometrie aus der bisherigen Zufahrt sowie die Mischauflösung und den Blattatlas aus der Größenprobe.

Für die zweite Nordzufahrt hat OpenAI Codex (GPT-6.3-Astra) außerdem die Grundformen der Kronen, Luftwurzeln, Pilzkörper, Hut- und Porenkarten, das Reisig und die Lichtprobe erstellt. Die im [Vergleich](nordtor.md) genannten Anleitungen, Fotovorschauen und Spielaufnahmen wurden nur angesehen. Keine Geometrie, Textur oder Figur aus Helldivers 2 ist in der Szene enthalten.

Für die dritte und vierte Nordzufahrt hat OpenAI Codex (GPT-6.3-Astra) die Ast- und Blattgeometrie, örtlichen Pilzgruppen, Verteilung der Jungbäume, Plattenkanten und Materialkarten überarbeitet. Gelände, Landeplatz und Baumgruppen außerhalb des Musters dienen dem Sichtvergleich in Blender. Die Tageslichtaufnahme verwendet eine separate neutrale Beleuchtung.

## Modellwechsel und Einzelprobe Punkt 1 und 2, 2. Januar 2027

Ab der Nacharbeit nach Probe 04 (2. Januar 2027) wechselte der Pflanzen-Thread wegen erschöpftem GPT-Limit auf **Google Gemini Neon** (über Antigravity/T3 Code). Gemini Neon sichtete echte Fotoreferenzen auf Wikimedia Commons (tropische Großblätter, Pandanus-Stützwurzeln, Baum-Astkragen), die projektinternen Artvorlagen (`11-Segelstaude.webp`, `Bruchstelle-04-Wurzeln.webp`) sowie die offiziellen Anleitungen von Blender (Remesh und Solidify), Polycount (Foliage) und SpeedTree (Branch Welding) und erstellte mit Python, NumPy, Pillow und Blender 5.3.1 (Cycles) die [Einzelprobe zu Punkt 1 und 2](nordtor-p12.md): die neue Großblattpflanze (`Faltsegel`) mit plastischen Segelfalten, warmer rotbrauner Unterseite (`Falte_Unten`), tiefem Bodenansatz und überarbeitetem oberem linken Quadranten von `Atlas_*`, den per OpenVDB-Voxel-Remesh verschmolzenen Stützwurzelbaum (`Stelzast`) mit anisotroper 3D-Rindenverschiebung aus dem bereits dokumentierten CC0-Weidenrinden-Scan (`Bark Willow` von Poly Haven), wuchsrichtungs-treuen UVs, Vertex-Color/AO-gesteuertem Rindenritzen-Moos und Flechten sowie beblätterten Lianen, die FBX-Rückimportprüfung, die Budget-Schätzung und die Vergleichsrenderings gegen Stand 04. Es kamen keine neuen Drittassets, Fotos oder Bildgeneratoren hinzu; die Beschriftung der Vergleichstafeln nutzt wie zuvor die lokale Systemschrift DejaVu Sans (DejaVu-Schriftlizenz, nicht im Projekt enthalten).

Für die [fünfte Nordzufahrt-Probe](nordtor.md) (Punkte 1–7, 2. Januar 2027) sichtete **Google Gemini Neon** echte Fotoreferenzen auf Wikimedia Commons zu Baumpilzen (*Ganoderma*/*Fomes*), Kannenpflanzen (*Nepenthes*) und Beton-Fugenabplatzungen (nur Ansicht, keine Übernahme) und erstellte mit Python, NumPy, Pillow und Blender 5.3.1 (Cycles) die überarbeiteten Texturkarten (`Atlas_*` Q0/Q1/Q3, `T_Boden_*` ausschließlich aus den bereits dokumentierten Poly-Haven-CC0-Scans `brown_mud_rocks_01` und `gravel_stones`, `Beton_*` ohne Holzstreifen aus `concrete_floor_damaged_01` und `gravel_stones`, sowie `Hut_*` und `Poren_*`), alle 51 FBX-Dateien, die hochaufgelöste `Quelle.blend`, die Prüfungen (`check05.py`, `route_check05.py`, `budget05.py`, `source_check05.py`), die 16 Kontrollbilder (`1.600 × 960 px`, als kompakte WebPs im Repo) sowie die Unreal-Einbauanleitung in `einbau.md`. Es wurden keine neuen Drittassets oder Bildgeneratoren hinzugefügt.

Für die [Nahsicht-Einzelstücke nach Nordzufahrt 05](nordtor-nah.md) (2. Januar 2027) übernahm **Google Gemini Neon** die Voronoi-Bruchwand- und Splittertechnik direkt aus dem projektinternen `bodenriss08`-Skript (`jam/welt`, Commit `7904739e`) und erstellte mit Python, NumPy, Pillow und Blender 5.3.1 (Cycles) die überarbeiteten Nahsicht-Einzelstücke (`Kannen` mit 7 Lebensstadien, `Hut`/`Poren` mit 3D-Wülsten und geschlossener `Stelzschirm`-UV-Naht, `Betonausbruch` mit 4,4-cm-Voronoi-Bruchwand/Brocken/Krümeln sowie OpenVDB-verschmolzene `Kielbaum`-Brettwurzeln) einschließlich der vier WebP-Prüftafeln (`Nah06_*.webp`). Es kamen keine neuen Drittassets, Fotos oder Bildgeneratoren hinzu; alle Materialien nutzen ausschließlich die bereits dokumentierten Poly-Haven-CC0-Karten und Vertex Colors (`Col`).
