# Tender Ovid · Übergabe der Figurenstudie

## Ziel und Urteil

Alter, hagerer Waffenpriester mit brauner Haut, hoher Fächerkrone, ölverschmutztem Brokat und tragbarem Werkzeug. Maßstab für glaubwürdige Nahansichten und Bewegung ist Helldivers 2. Die eigene Zeichnung ovid-04 bleibt maßgeblich. Sichtprüfung zuerst durch die 3D-Leitung, endgültiges Urteil beim Spieler.

Wörtliche Rückmeldungen in zeitlicher Folge:

> das model des menchen und sbesonders die kleidung sieht mir viel zu low level aus.

> Das, was an ihm am Gürtel hängt, schwebt auch irgendwie noch komplett in der Luft.

> Also da ist noch einiges zu tun, aber der Stoff sieht jetzt schon deutlich besser aus.

> Die Haut sieht irgendwie nicht gut aus und von mir ist die Handbewegung echt nicht schlecht, aber auch die könnte vielleicht ein bisschen besser sein.

> Auch der Hut passt irgendwie nicht richtig an den Kopf ran.

> Wir wollen richtig geile Charaktere haben. Wir wollen richtig geilen Stoff haben und wir wollen richtig geile Haut haben, und, und, und, und, und, alles.

## Stand am 2. Januar 2027 · Hautzonen, Glanz, hagere Form, Ohr und Hand (Runde 2 · Gemini Neon)

Arbeitsordner im lokalen Modellarchiv ist `ovid-neon-b3eac69`, die Datei heißt `Ovid_Neon2.blend` (137.908.611 Byte). `Ovid_Neon.blend`, `Ovid_Alter.blend` und alle älteren Fassungen bleiben unverändert.

### Was in Runde 2 umgesetzt wurde

1. **Haut nach Zonen statt Sandpapier:** Grobe Poren ausschließlich auf Nase, Nasenflügeln, Innenwangen und Kinnspitze (`PoreBig`), feinere Poren auf Stirn, Schläfen und Außenwangen (`PoreFine`), nahezu porenfrei auf Lidern, Lippen, Ohren und Hals. Gerichtete 50+-Falten in Geometrie und Shader an Stirn, Glabella, Augenwinkeln, Unterlidern, Mundwinkeln und Hals. Der bestätigte dunklere, verwitterte Hautton aus `concept-art-figuren/ovid-04.webp` bleibt erhalten.
2. **Glanzverteilung:** Spürbar leicht fettiger Glanz auf Nasenrücken, Nasenspitze, Stirnmitte, Unterlidrand, Jochbein und Lippen (`Sebum` 0,26–0,36, `OilCoat` bis 0,40), während Wangen, Kiefer, Ohren und Hals matter bleiben (`Sebum` 0,56–0,68, `OilCoat` 0,01–0,05).
3. **Hagere Form nach `ovid-04.webp`:** Höhere, klarere Wangenknochen, schmalerer Kiefer und sehniger Hals mit Kopfnickern, Kehlkopf, Halssträngen und Querfalten.
4. **Ohr:** Ohrmuschel (Concha), Y-förmige Antihelix-Knorpelgabel, Scaphagrube und Tragus vertieft; Ohrläppchen gleichmäßig verkürzt und sauber an den Kopf angelegt (kein hängendes oder geknicktes Läppchen).
5. **Rechtes Unterlid:** Tränenrinne weicher modelliert, Augen- und Unterlidbereich beim Altersflecken-Streuen ausgespart – der harte dunkle Fleck unter dem rechten Auge ist weg.
6. **Hand:** Übertriebene Echsenhaut-Mikrostruktur stark zurückgenommen, trockene matte Handhaut mit feiner Grundstruktur, deutlichen Adern, Sehnen, Gelenkfalten, Nagelbetten und aktivem Fingerkuppendruck (`GripPressure`).
7. **Prüfung nach Neubau:** `check.py` läuft auf `Ovid_Neon2.blend` über alle 56 Bilder (`0..55`) fehlerfrei durch (`head contact 0 0`, alle fünf Kontaktgruppen `[0, 0, 0, 0, 0]`; Kuppenabstände am Griff in der Haltepose: Zeigefinger 0,365 mm, Mittelfinger 0,146 mm, Ringfinger 0,351 mm, kleiner Finger 0,417 mm, Daumen 0,041 mm).

### Vergleich je Bereich gegen Entwurf und echte Fotos

| Bereich | Entwurf / Fotovorlage | Stand in `Ovid_Neon2.blend` | Was noch offen bleibt |
| --- | --- | --- | --- |
| Gesicht & Form | `ovid-04.webp`: hagerer älterer Priester, hohe Wangenknochen, schmaler Kiefer, sehniger Hals | Höhere Jochbeine, eingezogener schmalerer Kiefer, ausgeformte Kopfnicker, Kehlkopf und Halsfalten | Mimik und lebendiges Blinzeln folgen erst nach Freigabe der Grundform |
| Haut & Poren | [Hautfoto](https://commons.wikimedia.org/wiki/File:Human_Skin.jpg) & ältere Männer im Seitenlicht ([Suche](https://commons.wikimedia.org/w/index.php?search=old+man+portrait&title=Special:MediaSearch&go=Go&type=image)): grobe Poren an Nase/Wange, feinere an Stirn, glatte Lider, 50+-Falten | Klar getrennte Zonen ohne gleichmäßiges Sandpapier; echte Stirn-, Glabella-, Augen-, Mund- und Halsfalten; kein dunkler Fleck unter dem rechten Auge | Übertragung und Prüfung des Hautshaders unter Unreal 5.9 / Vergleich mit MetaHuman |
| Glanz | Nasenrücken, Stirn und Unterlid leicht fettig, Wangen und Hals matter | T-Zone und Unterlid mit feinem Sekundärglanz, untere Wangen, Kiefer und Hals spürbar matter | Verhalten unter laufendem Spiel-Licht (Lumen) noch offen |
| Augen | [Braune Iris Makro](https://commons.wikimedia.org/w/index.php?search=human+brown+eye+macro+iris&title=Special:MediaSearch&go=Go&type=image): bernsteinbraune Fasern, tiefer Lidschatten, kleiner seitlicher Lichtpunkt, kein weißer Keil im Profil | Faserige bernsteinbraune Iris, tiefe schwarze Pupille, kleiner scharfer Reflex seitlich auf der Iris, kopfgebundener Lidschatten, sauberes Profil | Blick- und Lidschlaganimation erst nach Abnahme |
| Ohr | Tiefes Innenrelief, anliegendes kurzes Ohrläppchen | Vertiefte Concha, Antihelix-Gabel, Scapha, Tragus und kurz anliegendes Läppchen im Grau- und Farbprofil geprüft | — |
| Haare, Bart & Leder | Kurz geschorenes graumeliertes Haar, auslaufende Stoppeln, dunkles genarbtes Kalbsleder | Geschlossene Haarkante über dem Ohr, organischer Schläfenansatz, weich auslaufende Stoppeln, dunkles CC0-Kalbsleder ohne Holz- oder Rostwirkung | — |
| Hand & Griff | [Alte Hände](https://commons.wikimedia.org/w/index.php?search=elderly+hands&title=Special:MediaSearch&go=Go&type=image): Adern, Sehnen, feine Gelenkfalten, flache Kuppen unter Last | Echsenhaut entfernt, matte gealterte Handhaut, Adern, Sehnen, Nägel und Kuppenabflachung, 56/56 Bilder überschneidungsfrei | Zwei winzige Goldschlaufen am unteren Saum von `Ovid_Sleeve_r` und leicht flache Werkzeugtasche gehören zum Gewand/Ausrüstungspass; Grifffilm erst nach Freigabe |

Bilder in Originalauflösung (24 Samples je Pixel):
- [Porträt](bilder/spare-ovid-neon2-portraet.webp) (1280 × 1280) · [Porträt im Seitenlicht](bilder/spare-ovid-neon2-seitenlicht-portraet.webp) (1280 × 1280)
- [Profil](bilder/spare-ovid-neon2-profil.webp) (1050 × 1050) · [Profil im Seitenlicht](bilder/spare-ovid-neon2-seitenlicht-profil.webp) (1050 × 1050)
- [Form in Grau](bilder/spare-ovid-neon2-grau.webp) (990 × 990) · [Profil in Grau](bilder/spare-ovid-neon2-grau-profil.webp) (990 × 990)
- [Handrücken](bilder/spare-ovid-neon2-hand-ruecken.webp) (1080 × 960) · [Daumenseite](bilder/spare-ovid-neon2-hand-innen.webp) (1080 × 960)
- [Ganzfigur](bilder/spare-ovid-neon2-figur.webp) (1040 × 1770)

Nächster Schritt: Sichtprüfung durch 3D-Leitung und Main, danach Grifffilm (erst nach Freigabe der Form) und Ableitung der Spielfassung für Unreal 5.9.

## Zwischenstand am 2. Januar 2027 · Augen, Falten, Leder und 56-Bilder-Griffprüfung (Gemini Neon)

Arbeitsordner im lokalen Modellarchiv ist `ovid-neon-1dee984`, die Datei heißt `Ovid_Neon.blend` (145.670.652 Byte). `Ovid_Alter.blend` und alle älteren Fassungen bleiben unverändert.

### Was sich verbessert hat

- **Augen repariert:** Grunddrehung am Kopfknochen bleibt beim Setzen der Blick-Keyframes erhalten. Hornhaut und feuchter Lidrand werfen keine Schatten und blockieren keine Umgebungsabschattung mehr. Der Lidschatten liegt kopfgebunden über dem Augapfel, sodass die bernsteinbraune Iris, die dunkle Pupille, der feine seitliche Lichtpunkt und der Profilblick ohne weißen Keil stimmen.
- **Nasen- und Wangenfalte:** Parallele Wangenlinie entfernt, Nasenfalte weich gewölbt, aufgemalte dunkle Faltenstreifen aus der Farbe entfernt.
- **Haare, Bart und Leder:** Haarlücke über dem Ohr geschlossen, organischer Schläfenansatz, weich auslaufende Stoppeln. Hut- und Kragenleder nutzen das bereits geprüfte CC0-Kalbsleder mit gleichmäßiger Box-Projektion (keine Holzmaserung, kein Rostglanz).
- **56-Bilder-Griffprüfung bestanden:** `check.py` läuft auf `Ovid_Neon.blend` über alle Bilder 0 bis 55 ohne Überschneidungen durch (`head contact 0 0`, alle fünf Prüfgruppen `[0, 0, 0, 0, 0]`). Das Formziel `GripPressure` flacht die Fingerkuppen beim Greifen ab (Abstände am Griff in der Haltepose: Zeigefinger 0,365 mm, Mittelfinger 0,146 mm, Ringfinger 0,351 mm, kleiner Finger 0,417 mm, Daumen 0,041 mm).

Bilder (Originalauflösung, 24 Samples): [Porträt](bilder/spare-ovid-neon-portraet.webp), [Profil](bilder/spare-ovid-neon-profil.webp), [Porträt im Seitenlicht](bilder/spare-ovid-neon-seitenlicht-portraet.webp), [Profil im Seitenlicht](bilder/spare-ovid-neon-seitenlicht-profil.webp), [Form in Grau](bilder/spare-ovid-neon-grau.webp), [Handrücken](bilder/spare-ovid-neon-hand-ruecken.webp), [Daumenseite](bilder/spare-ovid-neon-hand-innen.webp), [Ganzfigur](bilder/spare-ovid-neon-figur.webp).

### Offene Punkte für die nächste Runde (Rückmeldung von Main und eigene Prüfung)

- **Haut:** Wirkt noch überall gleichmäßig körnig wie feines Sandpapier und insgesamt zu matt. Poren müssen klar nach Zonen abgestuft werden (größer an Nase/Wange, feiner an Stirn/Schläfe, fast keine auf Lidern/Lippen), ergänzt um echte gerichtete Altersfalten (Stirn, Augenwinkel, Mund, Hals) und leicht fettigen Glanz auf Nasenrücken, Stirn und Unterlid gegenüber matteren Wangen. Der bestätigte dunklere Hautton bleibt.
- **Form:** Gesicht hagerer wie im Entwurf `ovid-04.webp` (höhere Wangenknochen, schmalerer Kiefer) und Hals sehniger statt glatt.
- **Ohr:** Innenrelief (Muschel, Knorpelgabel, Tragus) weiter ausformen, Ohrläppchen kürzer und dichter am Kopf.
- **Rechtes Unterlid:** Dunklen, harten Fleck unter dem rechten Auge entfernen.
- **Hand:** Übertriebene Hand-Mikrostruktur (`hand_boost = 1.75`) zurücknehmen (wirkt aktuell wie Echsenhaut), Adern, Sehnen und feine Gelenkfalten behalten. Zwei kleine Goldschlaufen am unteren Rand von `Ovid_Sleeve_r` bleiben als Gewandpunkt offen.

## Haltepunkt am 2. Januar 2027 · Gesicht und Hände aus der vollen Vorlage

Zwischenstand, **nicht abgenommen und nicht zum Zeigen**. Auf Anweisung von Main hier angehalten, Gemini Neon macht in diesem Thread weiter. Grundlage der Kritik ist die Rückgabe von 9d57944 durch die 3D-Leitung. Der Abschnitt „Aktueller Stand der Porträtprobe“ weiter unten beschreibt die zurückgegebene Fassung.

### Was sich geändert hat

Arbeitsordner im lokalen Modellarchiv ist ovid-alter-9d57944, die Datei heißt Ovid_Alter.blend (128.369.664 Byte). Ältere Ordner sind unverändert.

- **Ursache der glatten Formen gefunden.** Die CC0-Körpervorlage enthält drei Stufen Feinmodellierung, der bisherige Aufbau lud nur die erste. Ohrknorpel, Lider, Sehnen und Nägel fehlten deshalb. form.py überträgt alle drei Stufen auf Ovids Haltung, 677.442 statt 169.362 Punkte.
- **Kiefer repariert.** Die Anpassung des Nackens an den Kragen hatte auch das Kinn zusammengedrückt. Sie wirkt jetzt vorn nur noch am Hals.
- **Gesicht** in alter.py: eingefallene Wangen und Schläfen, Jochbein, müde Lider, Tränensäcke, Stirn- und Augenfalten, schmalere Lippen, längere Ohrläppchen. Die Nasenfalte ist eine Wölbung der Wange und endet neben dem Mundwinkel. Die Falte darunter ist eigenständig und flacher.
- **Hände** in hands.py: verzweigte Adern, Falten an den Gelenken, Beugefalten innen, Nagelfalz.
- **Haut, Augen, Haare, Leder** in derma.py: erster Durchlauf mit Zonen für Farbe, Glanz, Poren und Furchen, dunkles Kalbsleder an Reif und Kragen.

Bilder: [Form in Grau](bilder/spare-ovid-alter-grau.webp), [unveränderte Vorlage mit allen Stufen, noch mit altem Kiefer](bilder/spare-ovid-alter-vorlage.webp), [Porträt](bilder/spare-ovid-alter-portraet.webp), [Profil](bilder/spare-ovid-alter-profil.webp). Porträt und Profil sind schnelle Proben mit sechs Strahlen je Pixel.

### Was noch fehlt

| Teil | Stand | Offen |
| --- | --- | --- |
| Augen | Fehlerhaft. Iris nicht erkennbar, Augapfel fast schwarz, ein weißer Lichtbalken quer darüber | Vermutung, nicht geprüft: Die Abdunklung durch die Lider misst auch die durchsichtige Hornhaut dicht vor dem Augapfel und macht alles dunkel. Abdunklung stattdessen in die Augenfarbe malen, danach Lichtreflex beurteilen |
| Haut | Poren und feine Furchen sind in den Proben kaum zu sehen, die Haut wirkt weiter glatt | Mit mehr Strahlen nah prüfen, dann Tiefe der Struktur anheben. Ohr, Nacken und Haut über dem Ohr sind zu rot |
| Falten | In Grau tragfähig | Nasenfalte und Wangenfalte stehen im Porträt noch als zwei parallele dunkle Streifen. Weicher auslaufen lassen |
| Bart und Haare | Stoppeln laufen zur Wange aus | Kahle Stelle über dem Ohr, Haaransatz an der Schläfe noch zu gerade |
| Leder | Kein orangefarbener Glanz mehr | Maserung am Reif erinnert an Holz, quer statt längs verzerrt |
| Hände | Nur in Grau und im Schatten gesehen | Gelenkfalten im Licht prüfen. Druck der Kuppen am Griff fehlt ganz |
| Griff | **Ungeprüft** | Die neue Hand ist anders geformt, die alten Abstände und die Prüfung auf Überschneidungen gelten nicht mehr. check.py liest noch Ovid.blend |
| Unberührt | | Goldschlaufen unter der Manschette, flache Tasche, Vergleich neben Fotos im selben Licht, Kontrollfigur, Film, Mimik, Spielfassung |

### Nächste Schritte

1. Augen in derma.py reparieren und mit show.py als Porträt prüfen.
2. Hautstruktur sichtbar machen, Rot zurücknehmen, Haarlücke und Leder korrigieren.
3. Hand im Licht ansehen, check.py auf Ovid_Alter.blend umstellen und den Griff neu prüfen. Danach die Kuppen am Griff abflachen, als Formziel, das mit dem Zugreifen einsetzt.
4. Porträt und Profil im selben Licht, Seitenlicht, Grau, Hand von beiden Seiten und Ganzfigur neben echte Fotos stellen und an die 3D-Leitung geben. Der Grifffilm folgt erst danach.

### Bedienung

In den Arbeitsordner wechseln und `source env.sh` ausführen. `bash do.sh form` erzeugt die Grundform, nötig nur nach Änderungen an form.py. `bash do.sh clay NAME front three side eye mouth ear hand palm` rendert die Form in Grau, `bash sheet.sh NAME front three …` setzt die Bilder zusammen. `bash do.sh ovid` baut Ovid_Alter.blend neu und überschreibt sie, vorher also sichern oder den Namen in ovid.py ändern. `bash do.sh show portrait profile fast` rendert schnelle Proben, ohne `fast` in voller Größe, mit `rake` im Seitenlicht. gallery.py, finish.py, relief.py und gaze.py im selben Ordner stammen aus der alten Fassung. Der Ordner ovid-nahlicht-9d57944 ist ein abgebrochener Zwischenversuch und wird nicht gebraucht.

## Ausgangspunkt und Sicherungen

Die statische Spielfassung in art-source/soldiers/ovid ist ein älterer Übertragungstest. Die folgenden Ordner liegen im lokalen Modellarchiv. Ihre Blender-Dateien sind Arbeitsproben, keine Unreal-Exporte. Maße in Zentimetern, X nach vorn, Z nach oben.

- ovid-schnitt-3595bb7 mit Ovid_Atelier.blend. Die frühen aufgelegten Falten wurden durch zugeschnittene, vernähte und gefaltete Bahnen ersetzt.
- ovid-anatomie-3595bb7 mit Mensch.blend, Ovid_Griff.blend und Ovid_Arm.blend. Die alte Einzelhand und die frei hängende Ausrüstung sind verworfen. Ein zusammenhängender Körper mit 42.342 Punkten, 56 Knochen und 30 Fingergliedern trägt das Gewand. Zwei Beschläge halten die Tasche. rebuild.sh ruft source.py, anatomy.py, pose.py, fit.py, equip.py und fibre.py auf. verify.py und hardware.py prüfen Griff und Beschläge. flex.py bewegt den linken Ärmel über 36 Bilder. Der alte Griffclip läuft nach Bild 30 rückwärts und zeigt noch keine Last.
- ovid-portraet-3595bb7 ist der getrennte Arbeitsordner der neuen Probe. look.py und measure.py dokumentieren den Vergleich. In der alten Pose liegen die Lippen bei 168,4 cm, der Farbton saß 1,7 cm höher. Die Iris war eckig. Vorn stand das Kopfband rund 15 mm ab, Daumen und Zeigefinger endeten rund 6 und 4 mm vor dem Griff. Das Auge liegt bei 176,2 cm, die Krone endet bei 224,5 cm.

## Beobachtungen vor dem Umbau

Bei älteren Gesichtern im Seitenlicht liegen die tiefsten Schatten unter Brauen und Jochbein. Unterlider, Wangen und Mundwinkel fallen unterschiedlich ab. Die Schläfen werden grau. An der Nase bricht das Licht schmaler als an der Wange. Die Haut über den Sehnen alter Hände ist dünn, die Gelenke stehen kräftiger vor und die Kuppen werden beim Greifen flach.

Bei Mitren trägt ein schmales gepolstertes Band den Aufbau. Schwere Messgewänder bilden lange Falten. Seide wirft breite wandernde Reflexe, Leinen staucht sich kleinteiliger am Ellenbogen. Werkzeug drückt Leder aus der Form. Messing wird an den Griffstellen blank und bleibt in den Fugen dunkel. Im Spielvergleich fallen die getrennten Materialreaktionen und die Schatten zwischen aufliegenden Schichten auf.

## Aktueller Stand der Porträtprobe

Im Ordner ovid-portraet-3595bb7 liegen Ovid.blend und Mensch.blend mit eingebetteten Materialien. Ovid.blend basiert auf der gesicherten Armprobe. Die beiden älteren Ordner müssen für den Neubau erhalten bleiben. Das Porträt benutzt zusätzlich die Materialquellen aus ki-und-assets.md. Die große Blender-Datei bleibt lokal. Die ältere Spielfassung dient weiterhin nur als Importtest.

- do.sh startet Blender im Ordner art-source/soldiers/ovid. Die Umgebungsvariablen ROOT, OLD, OVID und B bezeichnen Arbeitsbaum, Körperprobe, Porträtprobe und Blender. Die aktuelle Studie verwendet Blender 5.2.1, Cycles auf der CPU und fünf Rechenstränge mit niedriger Priorität.
- finish.py erzeugt die bekleidete Figur. base.py erzeugt die Kontrollfigur im Unteranzug. sculptor.py und polish.py formen Körper, Gesicht, Augen, Haare, Haut und Reif. pose.py steuert die Fingerglieder anhand von joints.npz. refine.py ergänzt über gaze.py die Augenbewegung und passt die Porengröße des Gesichts an. loadtest.py führt Ärmelbewegung, Schulter, Hand und Gefäß zusammen.
- check.py vergleicht die bewegten Kontaktflächen nach dem Öffnen. stats.py misst die Modelle und prüft beide Gürtellager. gallery.py richtet die Werkstattansichten ein. movie.py und encode.sh erzeugen die Griffaufnahme. Vor einem erneuten Film einen neuen Ausgabepfad benutzen, weil vorhandene Einzelbilder übersprungen werden.
- Verworfen wurden die aufgemalten Brauen, ein einheitlicher Glanz auf der Haut, die eckige Pupille und der starre Griff. Stärkeres Einkrümmen allein führte zur Überschneidung von Daumen und Zeigefinger. Die seitliche Ausrichtung der Daumenspitze löst diesen Kontakt. Die alte Rückwärtsbewegung entfällt.
- Aktuell 56 Bilder bei 24 Bildern pro Sekunde. Die Abstände am Innenband liegen bei rund 0,2 mm, die Endglieder der fünf Finger bei 0,16 bis 0,27 mm zum Griff. Vollständige Messung, Bilder, Quellen und offene Punkte im [Prüfbericht](ovid-portraet.md).

Nächster Schritt ist die Beurteilung der Nahaufnahmen durch die 3D-Leitung und den User. Die Augen brauchen eine natürlichere Blickreaktion und der Mund eine bewegliche Gesichtshaut. Die Hautstruktur stammt aus einem Foto, die Falten aus der Geometrie. Die Unterkleidung ist weiter eine Passprobe. Erst nach der Sichtprüfung die Spielfassung ableiten, Stoff und Haut in Unreal 5.9 prüfen und mit MetaHuman vergleichen. Kein Projekt in 5.8 öffnen.
