# Sumpfwald an der Wegbiegung

**Probe auf 40 × 40 m.** Links stehen die Ansichten aus 1,65 m Augenhöhe und schräg von oben. Rechts stehen das bestätigte Sumpfland aus der Weltstudie und die neuen Rinden von Netzbogen und Stufenstamm. Der [Kernwald](kernwald.md) verwendet dieselben Bauteile auf dem Gelände von jam/welt.

![Weg, Ufer, Vorlage und beide Rinden](bilder/Sumpf-Probe.webp)

[Weg in voller Größe](bilder/Sumpf-Weg.webp) · [Ufer in voller Größe](bilder/Sumpf-Ufer.webp) · [Alle zehn Rinden](bilder/Hain-Rinde.webp)

Die beiden Sonnen stehen bei 156° und 4° Höhe sowie 163° und 7° Höhe. Die Himmelsplatte und der warme Entfernungsdunst dienen dem Blender-Prüfbild. Am Ende des Weges endet auch das Probestück. Es gibt keine Hintergrundkulisse. Die Schrägansicht zeigt die volle Dichte ohne Ausblendung nach Entfernung.

## Bewuchs und Freiraum

Die 15 Bäume stehen auf kleinen Erhebungen. An den Wurzeln und Ufern verdichten sich die Gruppen. Über dem Wasser hängen Moosfäden am niedrigen Bogen. Weitere Bögen und liegende Stämme verbinden die Baumgruppen. Auf dem Boden wechseln gefaltete Blattpolster, Farne und Moos mit Wurzelgeflecht und Rindenstücken. Die Arten 11 bis 25 nutzen vorhandene Teile, für die großen roten Segel die Sichelform aus der Detailprobe 11 mit durchscheinender Haut und dunklen Rippen. Das Material trennt unter anderem die glänzenden violetten Blasen von den rauen Schuppen und den hellen Enden der Türkisgabel.

Die [Fleckendaten](../../art-source/export/plants/hain/Flecken.json.gz) gelten nur für das lokale Testfeld. Ursprung in der Mitte, Zentimeter nach Osten, Süden und oben, Drehung in Grad. Die neun Rezepte enthalten Artenwahl, Größenfaktor, Zahl der Versuche und Radius in Metern. Die Einträge sind Bodenanker vor dem leichten Einsenken. Die kleineren Stufen sind Teilmengen der größeren. Alle Flecken haben keine Kollision. Baumholz, Bögen und liegende Stämme sind separat aufgebaut.

| Stufe | Anker vor Sichtweitentest | Unter 18 cm | Bis unter 80 cm | Ab 80 cm |
|---|---:|---:|---:|---:|
| Niedrig | 4.908 | 11 m | 24 m | 42 m |
| Mittel | 9.939 | 16 m | 34 m | 60 m |
| Hoch | 13.812 | 24 m | 48 m | 78 m |

Die Kurve hält beidseitig 1,28 m frei, die gerade Sichtachse 0,86 m und die Kampflichtung 3,36 m im Radius. Über 8,5 cm Wuchshöhe zählt der umschließende Radius der Pflanze. Für die Bäume und Verbindungen prüft das Skript die Eckpunkte unter 2,65 m lokaler Höhe. Die Freiräume sind für diese Probe gewählt. Gegnerlesbarkeit in Bewegung, Spielkollision und Bildrate sind in Unreal offen.

## Boden für den Weltbau

Die [Bodenmischung](../../art-source/plants/hain/silt.py) verwendet die Helfer aus [surfaces.py](../../art-source/plants/shore/surfaces.py) und die gepackten Bilder aus Ufer.blend. Nach dem Laden die Bildtabelle wie in [marsh.py](../../art-source/plants/hain/marsh.py) mit den vorhandenen Bildnamen füllen. Für das echte Gelände mit silt(True) die fünf Gewichte mud, moss, litter, path und bank aus terrain.sample als gleichnamige FLOAT-Attribute auf POINT lesen. Die lokale Probe verwendet silt() mit eigenen Weg-, Nässe- und Uferwerten. Im Höhenraster liegen 13,4 Prozent der Punkte unter dem Wasserspiegel, teils unter Schwimmblättern und Wurzeln.

Die Flächen nutzen forest_floor auf 164 cm und moss auf 72 cm. Lineare Farbfaktoren für Laub (0,84 / 0,63 / 0,46), Schlamm (0,42 / 0,32 / 0,28), Moos (1,05 / 1,17 / 0,33). Nässe dunkelt mit (0,48 / 0,55 / 0,57) nach und senkt die Rauheit von 0,87 auf 0,54. Am Ufer verstärkt die Maske den Glanz. Über den dunklen Rinnen liegen schmale Nebelschichten. Zwischen den Halmen spiegeln sich Himmel und Kronen. Auf dem Weg wechseln matte Erde, Trittspuren, Kies und einzelne flache Pfützen.

## Wiederholung und Größe

In art-source/plants das Blender-Skript hain/scene.py mit den Argumenten marsh audit und einem vorhandenen Ausgabeordner starten. Für den zweiten Blick over ergänzen, für kleinere Stufen low oder medium. check beendet nach den Prüfungen ohne Bild. Für hain/marsh_panel.py im selben Ordner die bestätigte 17-sumpfland.webp als ref.webp neben eye.png und over.png ablegen.

Die Vereinigungsmenge aus Baum-FBX und den verwendeten Bauteilen der Arten 11–25 umfasst klassisch 30.943.916 Byte oder mit Nanite-Quellen 27.661.472 Byte. Das sind Quellgrößen ohne Texturen, Uferdetails und prozedurale Zusätze. Die Gruppendaten belegen rund 191 kB komprimiert. Die Grenze von 40 MB für alle Pflanzen ist erst nach dem Unreal-Cook prüfbar. Die Probe enthält keine fertig importierten Unreal-Assets.
