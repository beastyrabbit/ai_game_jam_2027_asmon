# Auftrag: Zielhaltung, bei der das Auge hinter dem Visier liegt

Anlass: Messung der 3D-Leitung vom 2. Januar 2027, `3d-leitung/schulterpunkte.md` auf `jam/3d-leitung` 66a817e. In der Prüfhaltung aus Blender liegt das Auge 22,8 bis 25,9 cm seitlich neben der Visierlinie. Von außen zielt die Figur am Visier vorbei.

## Entscheidung

**Die Haltung entsteht im vorhandenen C++-Code, nicht als Control Rig und nicht als neue Aufnahme aus Blender.** [Main]

- `SolveProceduralPose` in `OutpostCharacterAnim.cpp` berechnet die Haltung heute schon je Bild: Becken 18 Grad und Oberkörper 22 Grad gedreht, dazu Arme, Waffe und Beine. Die Prüfhaltung aus Blender hat diese Drehung nicht. Im Spiel ist der Fehler deshalb voraussichtlich kleiner, gemessen ist er nicht.
- Eine Rechnung passt für jede Waffe, jede Körpergröße, jeden Blickwinkel, im Hocken und im Liegen. Eine feste Haltung aus Blender passt nur für einen Fall.
- Ohne neue Binärdateien im Repo und ohne Editor prüfbar.

Im Code fehlt bisher: Der Kopf neigt sich nicht, das Auge wird nirgends mit dem Visier verglichen, und `Stock` und `Shoulder_R` benutzt außerhalb der Tests niemand.

## Was zu bauen ist

Nur `OutpostCharacterAnim.*` und `Tests/OutpostCharacterAnimTests.cpp`. Branch `jam/zielhaltung`.

1. **Messen, was heute herauskommt.** Abstand vom Auge zur Visierlinie und von `Stock` zu `Shoulder_R` beim Zielen aus den vorhandenen Formeln ausrechnen, für Sturmgewehr, Schrotflinte und Patience. Diese Werte zuerst festhalten.
2. **Schaft an die Schulter.** Beim Zielen mit einer Langwaffe liegt `Stock` der Waffe am mitgedrehten `Shoulder_R`. Beide Hände bleiben an ihren Griffpunkten.
3. **Auge hinter das Visier.** Hals und Kopf drehen, neigen und leicht vorbeugen, den Rest macht der Oberkörper. Ziel: höchstens 1,5 cm seitlich und 1,5 cm in der Höhe. Die Blickrichtung bleibt auf dem Ziel. Grenzen so setzen, dass ein Mensch diese Haltung einnehmen kann: Kopf höchstens rund 25 Grad geneigt, Hals und Kopf zusammen höchstens rund 50 Grad gegen den Oberkörper gedreht. Ist das Ziel damit nicht erreichbar, den Rest melden statt den Hals zu verdrehen.
4. **Linker Arm** nie ganz gestreckt, mindestens 4 Prozent Reserve wie in der vorhandenen Regel.
5. **Zeigefinger am Abzug** beim Zielen und Schießen, sonst gestreckt neben dem Abzug. Die Winkel liefert das Sturmgewehr, bis dahin eine Schnittstelle mit klaren Platzhalterwerten.
6. **Weiche Übergänge** zwischen Hüfte und Zielen, ohne Sprung.
7. **Pistole** ohne Schaft: nur Auge, beide Hände und Finger.
8. **Körpergrößen vorbereiten:** `Shoulder_R` und Augenpunkt kommen als Werte je Figur herein. Vorgabe ist A01 Mittel mit 190 cm. Die Tabelle der anderen Größen wird erst mit dem Charakter-Editor eingebaut.

## Was gleich bleiben muss

- **Schießgefühl 7f5a804:** `Hand`, `Muzzle()`, Streuung, Rückstoß, Kamera und Ich-Perspektive nicht anfassen. Diese Arbeit ändert nur, was man von der Figur sieht.
- Kein Zittern, kein Gleiten der Hände, Füße bleiben am Boden.
- Auf Distanz bleibt die vereinfachte Haltung, damit viele Figuren wenig kosten.

## Prüfung

- Tests für alle drei Langwaffen und die Pistole: stehend, hockend, liegend, Blick von −60 bis +60 Grad in der Höhe und −55 bis +55 Grad zur Seite. Geprüft werden Auge zu Visier, Schaft zu Schulter, beide Hände, Armreserve, Winkelgrenzen.
- Ein kleines Python-Skript in `game/tools/` rechnet dieselbe Haltung nach und schreibt Gelenkpunkte und Drehungen als JSON. Feste Vergleichswerte daraus stehen auch im C++-Test, damit beide nicht auseinanderlaufen.
- Mit dem JSON stellt der Thread Sturmgewehr die Figur in Blender nach und misst Schaft, Hände, Helm und Auge an den echten Flächen.
- Zuletzt Bilder aus dem gebauten Spiel von vorn, von der Seite und schräg hinten.

`Shoulder_R` kommt erst nach dieser Prüfung in die Exportdaten.

## Zweite Runde, nach der Lieferung db652b6

Gemessen mit A01 Mittel, stehend, Blick geradeaus: Im bisherigen Spiel lag das Auge beim Sturmgewehr 5,0 cm seitlich und 18,0 cm in der Höhe daneben, der Schaft 34,5 cm vom Schulterpunkt entfernt. Jetzt stimmt die Höhe auf 0,4 cm und der Schaft liegt genau am Punkt. Seitlich sind es dafür 16,5 cm, bei der Schrotflinte 17,8, bei Patience 19,6. Die Pistole stimmt genau.

**Ursache: `Shoulder_R` sitzt an der falschen Stelle.** Mit 26 cm neben der Körpermitte liegt der Punkt außen auf der Schulterplatte. Ein Gewehr gehört in die Schultertasche zwischen Brust und Schulter. Mit einem Punkt weiter innen bei (6 / 10 / 164) cm erreicht dieselbe Rechnung 1,2 cm seitlich und 0,1 cm in der Höhe. [Main]

- **3D-Leitung und Sturmgewehr:** Neuen Anlagepunkt auf der echten Fläche von A01 suchen, zwischen Brustplatte und Schulter, an echten Fotos vom Anschlag mit Schutzweste geprüft. Er muss auf einer Fläche liegen, auf der die Schaftkappe satt aufsitzt. Passt die Form der Brustplatte dort nicht, einen Vorschlag für die neue Fassung von Spare 01 machen, nicht das alte Modell ändern. Danach die Werte für alle Körpergrößen neu.
- **Code:** Die Suche läuft heute für jede zielende Figur in jedem Bild, mit 14 Durchgängen über acht Werte. Das Ergebnis hängt nur von Waffe, Körpermaßen und Höhenwinkel ab. Deshalb einmal je Waffe und Körper eine Tabelle über den Höhenwinkel berechnen und im Spiel nur noch dazwischen mitteln. Die Bewegung des Vorderschafts bleibt außerhalb der Tabelle.
- Abnahme bleibt: höchstens 1,5 cm seitlich und in der Höhe, für alle drei Langwaffen.

## Dritte Runde, nach b53bd5d

Die Rechnung je Bild ist jetzt fast kostenlos, sehr gut. Die Tabelle der erlaubten Schulterpunkte zeigt aber X von 2 bis 4 cm. **Dort ist das Innere des Brustkorbs.** Die Brustplatte liegt bei etwa 14 bis 20 cm. Mit 1,5 cm Genauigkeit und einem Schaft auf der echten Oberfläche gibt es also keine Lösung. [Main]

Ein Grund ist die linke Hand: Der Vordergriff liegt beim Sturmgewehr rund 60 cm vor der Schaftkappe, deshalb muss sich der Oberkörper weit drehen, und das schiebt den Schaft nach außen. Neue Vorgabe:

- Der Schaft liegt auf der echten Oberfläche von A01, höchstens 1 cm Abstand, kein sichtbares Eindringen.
- Die linke Hand darf am Vorderschaft bis zu 10 cm nach hinten rücken, soweit das Modell dort eine Greiffläche hat.
- Die Suche startet von mehreren Haltungen aus, auch mit fast geradem Oberkörper (Drehung ab 0 statt ab 20 Grad).
- Abnahme: seitlich höchstens 4 cm, Höhe höchstens 1,5 cm. Von außen fällt das nicht auf. Geht auch das nicht, die beste Lösung mit Bildern aus Blender melden, dann entscheidet Main.
- Schrotflinte: Die linke Hand rückt höchstens 6 cm nach hinten, sonst streift der Handschuh beim Pumpen das Magazin. [3D-Leitung, gemessen an c436700]

**Ergebnis 7d6d171:** Mit zurückgerückter linker Hand und mehreren Startpunkten gibt es Lösungen auf der Brustplatte. Für alle drei Langwaffen gemeinsam: **X 12 bis 16, Y 6 bis 10, Z 160 bis 164 cm**, bester Punkt (12 / 6 / 161) mit höchstens 0,7 cm seitlich und 1,2 cm in der Höhe. Offen:

- Das Sturmgewehr prüft, ob die echte Fläche von A01 in diesem Bereich liegt.
- Alle Lösungen rücken die linke Hand fast die vollen 10 cm nach hinten. Bei der Schrotflinte sind nur 6 cm erlaubt, dort neu rechnen.
- Der Kopf ist in allen besten Lösungen um die erlaubten 25 Grad geneigt, das linke Schlüsselbein am Anschlag. Am Bild prüfen, ob das natürlich aussieht. Lieber 2 cm seitlicher Fehler als eine verkrampfte Haltung.

## Fünfte Runde, nach der Messung an den echten Flächen

Das Sturmgewehr hat Variante B (bb9062e) in Blender an den echten Flächen gemessen: `jam/3d-sturmgewehr` 7a702c7, `3d-sturmgewehr/uebergabe.md` Abschnitt 11 und `zielhaltung-varB-messung.json`. **Der Schulterpunkt ist (12 / 6 / 162) cm.** Der Kopf neigt sich dort nur 16 bis 21 Grad. [Main]

1. **Die linke Hand greift heute ins Magazin.** Neue Grenzen für das Zurückrücken je Waffe: Sturmgewehr 6,0 cm, Schrotflinte 6,0 cm, Patience 2,5 cm. Als Werte je Waffe in die Daten, nicht fest im Code, denn die neuen Modelle bekommen mehr Platz.
2. Damit neu rechnen, der Schulterpunkt bleibt fest. Abnahme wie bisher: seitlich höchstens 4 cm, Höhe höchstens 1,5 cm, Kopf höchstens 25 Grad, linker Arm mit 4 Prozent Reserve. Geht es bei einer Waffe nicht, die beste Lösung und den Grund melden, keine Grenze still lockern.
3. **Echte Fingerwinkel** für alle vier Waffen aus den JSON-Dateien desselben Commits statt der Platzhalter einsetzen.
4. Neue Referenz als JSON schreiben, das Sturmgewehr stellt sie noch einmal in Blender nach.

Der Helm berührt beim alten Modell den Schaft. Das löst das neue Modell von Spare 01, nicht der Code.

## Sechste Runde, nach der Nachmessung von bbc0b49

Nachgestellt in Blender, `jam/3d-sturmgewehr` 402a84b, `3d-sturmgewehr/uebergabe.md` Abschnitt 12. **Stehen und Hocken sind abgenommen.** Alle Finger liegen richtig, die Schrotflinte ist auch beim Pumpen frei. bbc0b49 kann in den gemeinsamen Stand. Offen:

1. **Liegen sieht falsch aus.** Die Figur stützt sich wie bei einem Liegestütz auf, Brust und Ellbogen hängen in der Luft. Richtig: Becken, Bauch und Oberschenkel liegen auf dem Boden, die Brust ist leicht angehoben, **beide Ellbogen stehen auf dem Boden**, Beine leicht gespreizt, Füße flach nach außen. Vorher Fotos vom liegenden Anschlag mit Schutzweste ansehen, nur ansehen. Gilt auch beim Kriechen, mit der Pistole und auf Distanz.
   - Zuerst messen: Wie hoch liegen im Spiel Kamera, Mündung und Kollisionskörper beim Liegen? Passt die Höhe nicht zu einer liegenden Figur, **nichts davon ändern**, sondern Werte und Vorschlag an Main melden.
   - Die Genauigkeit von Auge und Schaft darf im Liegen bis 4 cm in der Höhe nachgeben. Der Bodenkontakt geht vor.
2. **Linke Stulpe am Magazin** bei Sturmgewehr und Patience: Den linken Ellbogen etwas weiter nach außen drehen, bis Handgelenk und Unterarm frei sind. Die Hand bleibt, wo sie ist. Reicht das nicht, so lassen, die neuen Modelle bekommen mehr Platz.

Danach wieder eine Referenz als JSON für Blender.

**Ergebnis f6a4f5f:** Im Liegen liegen Becken und Bauch jetzt laut Rechnung auf dem Boden, beide Ellbogen stehen auf. Nachmessung in Blender läuft. Im Spiel sitzt die Kamera der Ich-Ansicht im Liegen mit 62 cm rund 14 cm über dem Auge der Figur, und der Kollisionskörper ist mit 120 cm so hoch wie im Hocken. **Entscheidung: nichts davon ändern.** Kamera und Mündung gehören zum angenommenen Schießgefühl 7f5a804. Beim ersten Spieltest gezielt ansehen: Wird man im Liegen getroffen, obwohl der Schuss sichtbar über einen hinweggeht? [Main]

## Siebte Runde, letzte, nach der Nachmessung von f6a4f5f

Gemessen mit echter Rüstung: `jam/3d-sturmgewehr` b92e7e3, `3d-sturmgewehr/uebergabe.md` Abschnitt 13. Stehen und Hocken sind unverändert gut. Im Liegen wurde mit den Knochen gerechnet, nicht mit der Dicke der Rüstung:

1. **Körper sinkt 2 bis 4,5 cm in den Boden.** Becken, Rumpf und Beine um 3,3 cm anheben, bei der Pistole die Brust um 4,5 cm. Die Dicke der Rüstung unter Becken, Brust, Knie und Ellbogen als Werte je Körper in die Daten, denn andere Rüstungen und Körpergrößen folgen.
2. **Ellbogen schweben 1,5 bis 4 cm.** Ziel für den Knochen ist 8,5 cm über dem Boden.
3. Die Stulpe am Magazin bleibt, wie sie ist. Das lösen die neuen Modelle. [Main]

Danach stellt das Sturmgewehr das Liegen einmal nach. Abnahme: höchstens 1 cm Eindringen oder Abstand an Becken, Brust, Knien und Ellbogen.
