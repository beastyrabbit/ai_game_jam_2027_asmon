# A1 · Der Räumer

| Offener Motor mit vier Gebetszetteln | Gesamtes Fahrzeug |
| --- | --- |
| ![Motor](pruefbilder/nah-motor.webp) | ![Räumer](pruefbilder/nah-dozer.webp) |

Eigener Entwurf für [A1](../spieldetails/lebendige-welt.md). Der Motor bleibt von hinten und von der Seite sichtbar. Die eingerissenen Zettel sind am Kühler befestigt. Das gewölbte Schild trägt einzeln ersetzte Schneiden, Flicken und Schweißraupen. Zwei Hubarme greifen an der Rückseite an. Am hinteren Ende sitzt die Leiter neben dem offenen Motor.

Die [Blender-Szene](../../art-source/world/raeumer.blend) zeigt einen Kettenumlauf im Stand, Heben und Senken und die Bewegung der Zettel. [Skript](../../art-source/world/raeumer.py) mit run.sh und den Argumenten `build_set.py raeumer Ausgabe.png 1500 24` neu bauen. Für das Motordetail `raeumer.py Ausgabe.png` verwenden.

## Einbau und Bewegung

[raeumer.json](../../art-source/export/world/raeumer/raeumer.json) enthält lokale Zentimeter für den gesamten Aufbau am Marker A1 Räumer. X vorwärts, Z oben, Ursprung am Boden. Die Ausrichtung am Hang und die zurückgelegte Strecke steuert das Spiel. Den querliegenden Baum aus dem Pflanzenpaket mit eigener Bewegung einsetzen. Einweiser seitlich neben der Schildbahn, Betender am Heck. Die acht Meter breite Zufahrt bleibt frei. Die Szene soll nach einmaligem Abspielen im geräumten Zustand bleiben.

- Auf jeder Seite laufen 44 identische Glieder. Pro Glied die gefahrene Strecke in cm zu startDistanceCm addieren und durch loopCm teilen. Den Rest als Weg auf der Kette verwenden. Start oben am hinteren Rad, gerade nach vorn, Halbkreis nach unten, gerade nach hinten, Halbkreis hinauf. Winkel in den Bögen gleich Bogenweg durch radiusCm. Unreal-Pitch gleich negativem Gesamtwinkel in Grad. Die Funktion track rechnet in Metern und Radiant. Kettenglieder und Gebetszettel ohne Kollision verwenden. Das Laufwerk trägt die Kollision. Die inneren Laufrollen bleiben fest.
- Beide Arme gleichzeitig von 0 bis 0,208 Radiant anheben. Unreal-Pitch positiv in Grad. Der Schildursprung liegt bei X = pivotXcm + armLengthCm × cos(Winkel), Z = pivotZcm + armLengthCm × sin(Winkel). Das Schild bleibt aufrecht. Hub rund 77 cm.
- Bei Gebet um die obere Befestigung pendeln. Unreal-Pitch in Grad aus dem negativen Winkel biasRad + amplitudeRad × sin(2π × Sekunden / periodSeconds + phaseRad) bilden. Die Vorschau enthält keine Geräusche oder Figuren.

## Messung

Acht [FBX](../../art-source/export/world/raeumer/) belegen 3.338.624 Bytes, 100 Platzierungen ergeben [162.408, 75.272 oder 28.652 Dreiecke](messwerte-raeumer.json). Abgesenkt an den sichtbaren Punkten gemessen 10,000 × 7,000 × 4,998 m. Schild 7 × 3 m. Kettenlauf, Zettelwinkel und Armgelenke nach Öffnen der Datei an sechs Zeitpunkten geprüft. Keine zusätzlichen Texturen. Schätzung für Hochkultur, Cult, Nest, Lager und Räumer zusammen 29–56 MB ohne Pflanzen. Die tatsächliche Paketgröße, Bildrate, Baumkontakt und Fahrbewegung in Unreal sind offen.

## Westliche Bucht

Die Bucht um (−62, 113) reicht von Ost −75 bis −49 und von Nord 100 bis 126. Der Marker „A1 Räumer“ bei (−55, 113) hat in Unreal yaw 180°, „A1 Hindernis“ bei (−64, 113) hat yaw 90°. Beide liegen auf +1,9608 m. A1 bleibt mindestens 12 m von der Straßenmitte entfernt. Den Räumer bis zum Kontakt heranfahren, dann Stamm und Schild gemeinsam um den Vorschlag aus `a1PushCm` verschieben, 3,50 m nach Westen. Der Stamm endet bei −67,50. Die Äste passen auch bei gemeinsamer Verschiebung östlich der Randsperre. Am Hang die Höhe entlang des Stamms und die Fahrzeugneigung an die Zufahrt anpassen. Die Prüfung umfasst die Grundrisse mit Krone, Teller und Ästen, der bewegte Kontakt bleibt ein Spieltest.

Den Wurzelteller am Stamm mitbewegen. Die Grube bleibt an der Ausgangsstelle. Die vereinbarten lokalen Mittelpunkte liegen bei [−913, −12, 0] und [−1020, −12, 0] cm. Der äußerste Grubenrand bei −1292 cm bleibt nach Drehung auf Nord 125,92 m innerhalb der Bucht.
