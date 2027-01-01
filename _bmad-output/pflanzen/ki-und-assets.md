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
