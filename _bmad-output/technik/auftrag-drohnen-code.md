# Auftrag D1: Eigene Drohnen bauen und mitnehmen

Vorlage: `spieldetails/drohnen.md` und `drohnen/baukasten.md` auf `jam/drohnen`. Wunsch des Users: viele herstellbare Drohnen, an der Werkbank einen Bauplan wählen und passende Teile tauschen.

Branch `jam/drohnen-code`, Basis `origin/jam/spiel`. Er kommt erst nach dem ersten erfolgreichen Bau des Kerns in `jam/spiel`.

1. **Daten:** `drones.json` mit allen 30 Bauplänen aus der Vorlage: Name, Stufe, Maß, Antriebsplätze, Anschlüsse, erlaubte Teile, Einsatz. Unpassende Kombinationen sind gesperrt, mit verständlichem Grund.
2. **Begleiter im Spiel, zuerst drei:** D01 Mote leuchtet dunkle Ecken aus, mit echtem Licht. D14 Gleaner sammelt eigene Beute in der Nähe ein. D12 Watchbill schießt auf das Ziel, das man schon bekämpft. Diese drei kommen ohne Bergbau und Analyse aus.
3. **Regeln:** Eine aktive Drohne, sie belegt den Geräteplatz. Der Server entscheidet. Sie fliegt seitlich hinter der Schulter, nie im Visier oder in der Kamera, und hält keine Kugeln auf. Beim Tod parkt sie, bis man wieder steht. Die Rettungsdrohne bleibt davon getrennt. Höchstens ein echtes Licht je Drohne.
4. **Werkbank-Fenster:** Bauplan wählen, zwei bis vier Plätze tauschen, Vorschau drehen, bauen. Aussehen nach dem freigegebenen Umbau der Waffen. Keine Bilder aus dem gesperrten Testmaterial.
5. **Modelle fehlen noch.** Saubere Anschlüsse über Daten, im fertigen Spiel nie ein Platzhalter: Ohne Modell ist die Drohne nicht baubar.
6. **Materialien:** Die Zutaten der Vorlage stehen in den Daten. Solange es die Berufe nicht gibt, gelten Baupläne aus Beute und Quests und ein einfacher Preis aus vorhandenen Gegenständen. Den Vorschlag dafür in der Übergabe nennen.

Tests: erlaubte und gesperrte Kombinationen, ein Geräteplatz, Mitspieler sehen dieselbe Drohne, Tod und Aufstehen, Speichern und Laden, Gleaner nimmt niemandem fremde Beute weg, Watchbill greift nichts an, was man nicht selbst bekämpft.

## Nachbesserung nach der Gegenprüfung von a0be117

Gegenprüfung durch einen zweiten Neon-Thread. Die Punkte 1, 2, 3 und 4 hat Main am Code bestätigt. **Der Zweig darf noch nicht in `jam/spiel`.** Zeilen gelten für a0be117.

1. **Die Drohne fliegt im Bild** (`OutpostCompanionDrone.cpp:69–95`). Die Kamera sitzt über der rechten Schulter, die Drohne auch. Sie gehört auf die linke Seite. Beim Zielen zieht sie sich hinter die Kamera zurück, große wie Watchbill weiter und höher. Auch beim Blick steil nach oben oder unten und in engen Räumen bleibt das Bild frei. Der Test benutzt die echten Kamerawerte aus `OutpostCharacter`, auch in der Ich-Perspektive.
2. **Bauen nur an der Werkbank** (`OutpostInventory.cpp:3717–3856`). Der Server prüft Nähe und Leben. Der gespeicherte Bauplan entsteht aus den geprüften Plätzen, nie aus der rohen Liste des Clients, mit fester Höchstlänge.
3. **Seelenkraft** (`OutpostEnemy.cpp:1154–1164, 2239–2249`). Hat der Spieler selbst mit einer Waffe getroffen, bekommt diese Waffe die Seele, auch wenn Watchbill mehr Schaden gemacht hat.
4. **Last:** Watchbill sucht höchstens alle 0,15 s und prüft die Sichtlinie erst, wenn das Ziel überhaupt erlaubt ist. Vorhandene Modelle einmal merken. Modelle im Spiel nicht synchron laden.
5. **Nur Drohnen anbieten, die im Spiel etwas tun** (`OutpostDroneBench.cpp:146–152, 304–310`). Modell vorhanden und Begleiter fertig, beides.
6. **Fenster schließt** bei Tod, Gespräch und Ende und nimmt danach keine Eingaben mehr an. Die fehlende Abhängigkeit im `OutpostInputRouter` ergänzen.
7. **Getauschte Teile sind zu sehen**, in der Vorschau und für alle Mitspieler.
8. **Bau:** ungenutzte Felder in Shipping (`OutpostDroneBench.h:267–268`), `UPROPERTY` an der Map mit schwachen Zeigern (`OutpostCompanionDrone.h:285`), `SetNetCullDistanceSquared` benutzen.
9. **Tests:** echte Kamera, Abschuss durch Watchbill mit Spielerwaffe, alter Spielstand ohne Drohnen, Bauen fern der Werkbank und im Liegen, Verbindungsabbruch ohne doppelte Drohne.
