# Lebendiger Sumpfwald

Der User findet die Richtung des [Artenblatts](arten.webp) gut. Keine Nummer wurde ausgeschlossen. Die bisher gesehenen 3D-Ansichten wirken ihm zu schlicht. Die folgenden Beispiele sind Vorschläge für den Bau und die Prüfung im Spiel. Sie wurden noch nicht in Unreal getestet.

## Wind und Berührung

Eine Böe läuft sichtbar durch benachbarte Pflanzen. Schwere Teile reagieren später als leichte. Gegenläufige Neigung und unterschiedliche Nachlaufzeiten verhindern, dass ganze Gruppen im gleichen Takt schwingen. In Windpausen kommen die meisten Formen zur Ruhe.

| Nummern | Ohne Berührung | Beim Durchlaufen |
|---|---|---|
| 01, 07, 08 | Stamm bleibt stehen. Fächerränder biegen sich. Bei 01 pendelt die Kapsel nach der Böe nach. | Nur erreichbare Fäden und niedrige Zweige weichen der Schulter aus. |
| 02, 04, 05, 09 | Hängende Stränge bewegen sich in unterschiedlich schweren Bündeln. | Stränge teilen sich vor der Figur, streifen seitlich vorbei und fallen nacheinander zurück. Durchgänge offen lassen. |
| 03, 06, 10, 11 | Lange Blätter verdrehen sich von der Spitze her. Rote Segel fangen kurz das Licht. | Blatt in Laufrichtung und seitlich wegdrücken. Der Ansatz bleibt fest. Beim Zurückschnellen einmal leicht überschwingen. |
| 12–19 | Röhren und dicke Blasen bewegen sich weniger als dünne Halme und Kelche. | Nur berührte Teile knicken weg. Blasen zittern kurz, ohne dass der ganze Busch rutscht. |
| 20–25 | Pilzhüte und Steine bleiben fest. Schwimmteller treiben langsam und Moosfäden zittern. | Schwimmteller kippen am Rand der Wasserwelle. Die Wurzel bleibt liegen, nur ihre Triebe federn zurück. |

Für den ersten Spieltest mit einer Figur und einem Trupp durch dieselbe Gruppe gehen, rennen, stehen bleiben und rückwärtsgehen. Verbogene Blätter dürfen beim Stillstand nicht durch die Figur zurückspringen. Beim Weggehen weich zurückfedern. Reaktion in der Nähe auf Blätter und Ranken begrenzen, aus der Ferne nur die großen Bewegungen zeigen.

## Leben in der Luft

- **Häutchen von 01.** Eine reife Kapsel löst gelegentlich eine dünne, durchscheinende Hülle. Sie dreht und faltet sich im Seitenwind, bleibt an einer Wurzel hängen oder landet auf dem Wasser. Die Hülle übernimmt die goldenen Rippen der Fächer.
- **Schwebefäden von 05.** Kleine dunkle Kerne mit zwei langen, blassen Bändern lösen sich aus dem Schleier. Der Kern zieht voraus, die Bänder folgen zeitversetzt. Im Windschatten hängen sie kurz in der Luft. Ein vorbeilaufender Spieler wirbelt sie seitlich hoch.
- **Sporen von 23.** Einzelne Moospolster geben beim Streifen einen kurzen, flachen Schwall matter Sporen frei. Nach wenigen Schritten verlieren sich die Punkte.

Nur einzelne Gruppen gleichzeitig aktivieren. Vor Gegnern, Zielen und Angriffswarnungen den Blick frei halten. Kein dauerhaftes Leuchten, das mit Beute verwechselt werden kann.

## Unterschiedliche Wuchsformen

Bei 05 zuerst den Verlauf des tragenden Astes wechseln, danach die Länge der Vorhänge. Eine Variante wächst weit nach links und hängt bis ins Wasser. Eine zweite knickt rechts steil nach oben und trägt nur außen kurze Stränge. Eine dritte teilt sich tief in zwei ungleich hohe Arme mit einer Lücke dazwischen. Die vierte hat einen abgebrochenen Hauptast und treibt seitlich neu aus.

Bei 02 zwei Wurzelbögen am Fuß und an der Spitze getrennt versetzen. So entstehen ein schmaler hoher Schlitz, eine breite begehbare Öffnung, ein seitlich aufgebrochener Stamm mit faseriger Bruchkante und eine fast zugewachsene Höhlung. Bei begehbaren Varianten müssen sichtbares Loch und Durchgang übereinstimmen. Auf Hauptwegen 4 m Breite und Höhe freihalten. Kleine Löcher mit Wurzeln sichtbar schließen, falls sie nicht passierbar sind.

Varianten nebeneinander als dunkle Umrisse prüfen. Andere Farben, Drehungen oder Größen allein zählen nicht als eigener Wuchs.

## Detailprüfung

Den Technikstand jam/pflanzen, Commit aba64b1, getrennt von der künstlerischen Freigabe behandeln. Die Punktfarbe Rot enthält Windgewichte. Für Faden und Kapsel reicht ein gemeinsamer konstanter Wert allein nicht zum Pendeln. Den Aufhängepunkt mit dem Fächer mitführen, den Faden darum schwenken und die Kapsel am freien Ende mitnehmen. Die übrigen Farbkanäle für Licht und Harz erhalten.

Erste Probe mit 01, 05 und 11 im selben Licht wie im [Panorama](../../17-sumpfland.webp). In einer Nahaufnahme Rindenfasern, unregelmäßige Gelenke, durchscheinende Adern, Harz und beschädigte Blattkanten mit der [Malvorlage](../01-pflanzen.webp) vergleichen. Aus Spielhöhe müssen die Krone und die Staffelung der Zweige erhalten bleiben. In der Ferne zuerst feine Fasern vereinfachen. Beim Wechsel der Detailstufe auf springende Baumformen und plötzlich stillstehende Kronen achten. Ein kurzer Gang bei Windstille, Böe und Berührung zeigt mehr als ein einzelnes Standbild.
