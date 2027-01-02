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
