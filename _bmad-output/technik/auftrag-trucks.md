# Auftrag S1: Militärstraße und fahrende Trucks

Wunsch des Users vom 2. Januar 2027: eine große, befestigte Straße mit Lampen am Haupteingang, vielleicht mit Fahrzeugen darauf. Was man sieht, steht in [lebendige-welt.md](../spieldetails/lebendige-welt.md) unter "Straßen, Wege und Trucks".

| Teil | Wer |
| --- | --- |
| Straße in zwei Zuständen, Lampen, Fahrspur mit Breite, Haltepunkten und Wendeplatz | 3D-Pflanzen auf `jam/pflanzen` |
| Truck mit getrennten Rädern, Lichtern und Plätzen für die Fahrer | 3D-Welt auf `jam/welt` |
| Fahren, Anhalten, Übertragen an alle Spieler | Menüs programmieren auf `jam/menue`, eigene Dateien `OutpostTraffic.h` und `.cpp` |
| Zustand der Straße umschalten, Import | Bau und Test, wie bei K1 |

## Verhalten

- Trucks fahren erst in der Phase "fertig" nach der großen Welle. Vorher gibt es keinen Verkehr.
- Höchstens zwei Trucks gleichzeitig. Einer kommt alle paar Minuten, hält am Tor, lädt kurz aus und fährt wieder weg. Abstand und Haltezeit stehen in einer Datei.
- Der Fahrplan hängt nur an der Serverzeit, so wie der Kulissenflug aus 87f8216. Alle sehen denselben Truck, auch wer später dazukommt. Übertragen werden nur Abweichungen durch Anhalten.
- Keine Physik. Der Truck folgt der Linie, neigt sich mit dem Boden, Räder drehen passend zum Weg, die Vorderachse lenkt.
- **Er hält für Spieler, Begleiter und Bewohner an**, rund 6 m vorher, und hupt einmal. Nach 20 Sekunden fährt er langsam rückwärts oder wartet weiter, er schiebt und verletzt niemanden.
- Spieler können nicht einsteigen, aber mitfahren, wenn sie auf der Ladefläche stehen. Ist das im ersten Schritt zu aufwendig, rutschen sie sicher herunter.
- Im Kampf am Tor kommt kein neuer Truck. Ein fahrender Truck hält außerhalb an und kehrt um.
- Gegner beachten Trucks nicht. Trucks nehmen keinen Schaden. Kugeln prallen ab.
- Scheinwerfer sind echte Lichter, höchstens zwei je Truck, ohne Schatten in der Ferne.
- Fehlen Straße, Truck oder Linie, läuft das Spiel ohne Verkehr weiter und schreibt eine Warnung.

## Abnahme

Tests: gleicher Ort bei gleicher Serverzeit auf zwei Clients, späterer Beitritt, Spieler steht im Weg, kein Verkehr vor der Phase "fertig", Kampf am Tor, fehlende Dateien. Später im Spiel: Bildzeit mit zwei Trucks und Bilder bei Tag und Nacht.

## Lieferungen

- **Truck, `jam/welt` 668e8f3:** `art-source/export/world/outlook/szene.json` unter `vehicle`, nach `core_install.py` in `World/core.json` unter `outlook.vehicle`. `SM_Outlook_Lastwagen` ist der Rumpf, `SM_Outlook_Rad` wird sechsmal verwendet. Radpunkte in lokalen Zentimetern, +X ist vorn, Radius 74,3 cm, Vorderachse bis ±35°. Drehung des Rads in Grad: Weg / `radiusCm` × 180 / π × `spinSign`, nach dem Lenkwinkel lokal anwenden. Zwei Scheinwerfer und zwei Rücklichter unter `lights`, Plätze unter `seats`. Anleitung `_bmad-output/welt-modelle/kern-einbau.md`.
- **Straße und Fahrspur, `jam/pflanzen` c6d927a:** `art-source/export/plants/hain/Zufahrt.json`, Anleitung `_bmad-output/pflanzen/zufahrt.md`. 293 Punkte unter `route.samples` mit Ort in cm, `yaw`, `pitch`, Fahrtrichtung `gear` und Pause `holdS`. Vom Halt vor dem Nordtor zum Landedeck, Wende in fünf Zügen mit 740 cm Radius, auf derselben Spur zurück. **Die Spur ist einspurig, es fährt immer nur ein Truck**, das ersetzt die zwei aus dem Abschnitt Verhalten. Abfahrt alle 240 Sekunden. Bei fahrenden Trucks die Einträge aus `route.previewOnlyIndices` und deren Lichter weglassen. Zustände `strasse_alt` am Anfang und `convoy` in der Phase fertig.
