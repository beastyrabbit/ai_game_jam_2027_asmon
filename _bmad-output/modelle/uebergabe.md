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
