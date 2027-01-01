# Clemency · Weltkarte und Minimap

[Spielerkarte öffnen](spielerkarte.html) · [Interne Baupläne](karte.md) · [Orte und Geschichte](../spieldetails/welt.md)

**Am 01.01.2027 für die erste Umsetzung freigegeben.** Größe, Bedienung und automatischer Ebenenwechsel bleiben. Die Probe läuft im Browser. Der Einbau in Unreal steht aus. Der User hat auch den gemalten Atlas verworfen. Sobald das Gelände weit genug gebaut ist, wird es senkrecht von oben aufgenommen. Aus diesen Aufnahmen entstehen sowohl die Spielerkarte als auch die Minimap. Das Mausrad führt ohne Ansichtswechsel vom ganzen Planeten bis zur Reichweite der Minimap.

## Was heute ausprobierbar ist

[Zoomprobe öffnen](spielerkarte.html). Die erste Ansicht zeigt die Halle im Rohbau von Post Relief. Dem User gefällt die Gestaltung der Zoomprobe grundsätzlich. Die Beschriftung und die Farben dienen dem Test der Bedienung. Die endgültige Gestaltung folgt der fertigen 3D-Welt.

- Auf **Planet** gehen, auf den Punkt bei The Lenience zeigen und mit dem Mausrad bis in den Hof zoomen. Bei großer Entfernung greift der Zoom auch den Ortsnamen. Im Nahbereich bleibt die Stelle unter dem Mauszeiger stehen. Ziehen verschiebt den Ausschnitt. Regler, Plus und Minus bedienen denselben Zoom. Planet, Insel und Übersicht sind Abkürzungen. Die Übersicht zeigt jeweils den ganzen Grundriss der aktuellen Ebene.
- **Zum Pfeil** zeigt die nächste Vergrößerung am Beispielstandort. Die kürzere Seite der großen Karte deckt dann genau den Durchmesser der Minimap ab. Als Arbeitswerte gelten 176 m im Freien, vorläufig 88 m in der Halle und 44 m im Nest. Die Zahl am Regler gibt die Länge dieser Seite an. Der Maßstab links unten passt sich laufend an.
- **Position der Figur** simuliert drei Standorte an derselben Stelle, zwei Meter westlich und 15 Meter südlich der Spindel. Die Spielfigur steht auf der Dachterrasse (+24 m), in der Halle (0 m) oder unten in der Höhle (−26 m). Der Regler gehört nur zum Test. Die Zuordnung folgt dem betretenen Raum. Der runde Ausschnitt unten rechts lässt sich im Nahbereich ausblenden.
- Der Planet und die Insel haben vorerst nur geplante Küsten und Ortsnamen. Viele Bereiche zwischen den Maßstäben sind deshalb leer. Beim Vergrößern erscheinen keine erfundenen Wege. Die Bezeichnungen der sechs Regionen helfen im Test bei der Orientierung. Im Spiel erhalten unbekannte Gebiete nur ihren Umriss und bei Auswahl „Status: fine“.

## Automatischer Wechsel im Spiel

Der User hat die Zuordnung nach Standort festgelegt. Beide Karten zeigen die Umgebung, in der die Figur sich bewegt. Auf Mount Courtesy sieht man den Bergrücken. Im Stollen darunter sieht man dessen Verlauf. In einem Gebäude verschwinden Dach und darüberliegende Geschosse, beim Verlassen kommt die Außenansicht zurück. Das gilt auch bei einem Loch im Dach und bei Innenräumen auf derselben Höhe wie der Vorplatz.

Für den Wechsel den tatsächlich betretenen Raum und die begehbare Ebene der Figur auswerten. Ein einzelner Höhenwert ist dafür ungeeignet. An Türen, Treppen und Aufzügen wechselt die Ebene beim Übertritt. Solange die Zuordnung unsicher ist, etwa bei einem Sprung, die letzte gültige Ebene halten. Beide Karten im selben Bild aktualisieren. Beim Zoomen oder Verschieben bleibt der Aufenthaltsort der Figur maßgeblich. Eine Markierung auf einer anderen Ebene zeigt zunächst den Weg zum Zugang.

Die Demo ist ein Quadrat im Norden der Insel. Ihr Kern umfasst zunächst das Landedeck, die Zufahrt, Post Relief und das Nest darunter. Die Strecke vom nördlichen Deckrand bis zur Südmauer ist 296 m lang. Erst die Ausbaustufe mit Straße, Sumpf und Lager nutzt die ganze Demo-Region. Die übrigen fünf Regionen bleiben beim Jam Fernziele. Der Rahmen der Insel umfasst einschließlich Meer 120 km². Der ursprüngliche Plan der Küste umschließt rund 73,2 km² einschließlich Flüssen und Steilhängen. Die tatsächlich begehbare Fläche hängt vom späteren Gelände ab.

## Die Oberfläche von Clemency

Die Planetenansicht zeigt alle Längengrade und beide Pole, Norden oben. Als Größenannahme dient ein Äquatorumfang von 28.800 km. Die Insel liegt am Äquator auf dem Nullmeridian, im Meer zwischen den großen Landmassen. Bei 30 km pro Zeicheneinheit erscheint sie als Punkt. Erst die nächste Ansicht zeigt ihre Küsten. Ein kleiner zusammenhängender Schauplatz erlaubt den Blick vom Dach bis in die Hauptstadt und zu den Anflugringen.

Der vorläufige Umriss des Planeten übernimmt die acht großen Landumrisse der ersten Fassung mit Startwert 73. Anflug und Wandbild sollen dieselbe Vorlage verwenden. Als Wiedererkennungszeichen dienen der lange Sporn der westlichen Landmasse, die breite Bucht unter dem östlichen Gebirge und die beiden gegenüberliegenden Inseln im Südosten. Der alte Name bleibt auf dem Wandbild. Auf der Karte des Cult steht nur Clemency.

Im Westen staut sich Regen am langen Gebirgsrücken und speist ein bewaldetes Flussdelta. Im Osten ziehen sich bewachsene Niederungen vom Hochland bis ans Binnenmeer. Südlich des Äquators teilen Gebirgskämme die Küstenwälder. Der breite Gürtel in der Mitte ist feucht und heiß. Die übrigen Küsten geben der Welt beim Anflug und der Meldung über die verstummten Posten einen räumlichen Zusammenhang. Sie eröffnen keine zusätzlichen Spielregionen. Die 412 Meldungen aus H9 bilden keine Liste von 412 sichtbaren Kartensymbolen.

## Die zusammenhängende Spielwelt

Kilometer ab Post Relief, Ost und Nord positiv. Die Karte reicht von −7 bis +5 km Ost und von −8 bis +2 km Nord. Der Hof liegt bei (560, 160) in der Zeichnung mit 960 × 800 Einheiten. Für jeden Kilometer nach Osten 80 addieren, für jeden nach Norden 80 von der zweiten Zahl abziehen. Die Demo belegt im Lageplan das Quadrat zwischen (500, 100) und (620, 220). Die Zoomprobe verwendet direkt Meter.

| Region und Mittelpunkt | Ost / Nord in km | Landschaft und Weg zum nächsten Posten | Wichtigstes Ziel |
| --- | --- | --- | --- |
| The Lenience | 0 / 0 | Hohe Ruine im nördlichen Sumpfwald. Im späteren Spiel über die instand gesetzte Nordbrücke nach Westen oder über die östliche Flussquerung zum Flugfeld | Under Relief unter der Halle |
| Plenty | −4,70 / −1,35 | Lagerhäuser an den verzweigten Armen des großen Stroms. Dämme und Frachtbrücken führen vom Hafen zu Mine und Stadt | Speicher für die Versorgung |
| Deep Kindness | −4,65 / −5,45 | Abfallende Erzterrassen im Südwesten, Raffinerie am Rand der Grube. Die Frachtstraße folgt dem Bergrücken bis zum Turmwald | Tiefste Sohle und Munitionsversorgung |
| Safe Arrival | +2,65 / −3,90 | Freie Landebahnen unter drei Anflugringen. Am östlichen Fluss entlang über das Vorfeld zum Stadtring oder nach Süden zum Wald | Unterirdische Leitzentrale für Verstärkung |
| The Glass Wood | +0,70 / −6,50 | Helle Türme über dem südlichen Wald. Die Leitungstrasse führt nordwärts zum Stadtring | Turm der Hochkultur für die Stromversorgung |
| Forbearance | −1,10 / −3,00 | Vier Zufahrten am Stadtring. Die breiten Außenbezirke gehen in ein dichtes Zentrum um den dunklen Turm über | Raid unter der Stadt |

**Wege und Fortschritt.** Der äußere Straßenring verbindet die fünf umliegenden Regionen. Plenty, Deep Kindness und Safe Arrival sind in freier Reihenfolge erreichbar. Die Straße westlich umgeht den Hafen über den Damm, die Südroute den Stadtkern. Die vier Zufahrten der Stadt laufen über die äußeren Kontrollpunkte. Straßen dürfen schon sichtbar sein, bevor das Ziel seiner Stufe entsprechend bespielbar ist. Der Turmwald versorgt die Stadt, Forbearance bildet den Abschluss.

**Blick vom Dach.** Von der Terrasse liegt der Baum bei 169°, die Stadt in 3,18 km Entfernung bei 200°, die Anflugringe bei 146° und die Mine bei 221°. Der Wald verdeckt den Boden der entfernten Orte. Die Lichter und oberen Bauwerke bleiben frei. Die Straße macht einen Bogen um die Schlucht. Ein gerader Weg aus dem Sumpf in die Stadt würde die Flussgrenze der Demo durchbrechen.

## Was die Spielerkarte ausblendet

Im internen [Regionsplan](the-lenience.svg) bedeuten die Zahlen 70, 63 und 71 die Sekunden vom jeweiligen Tor zum Ziel bei normalem Lauftempo ohne Kampf. Weiß gestrichelt sind Nebenwege, hellblau gestrichelt sind Blickrichtungen, grün sind Halte der Patrouillen. Im [Kernplan](kern.svg) zeichnet die weiße Spur den Lauf während der Welle nach. Diese Zeichen kommen nur in den Bauplänen vor.

## Daten für die Draufsicht

Für die Probe projiziert [draufsicht.py](draufsicht.py) den gebauten Grundriss aus `game/Content/Data/graybox.json` in [Außenansicht](post-relief.webp), [Erdgeschoss](halle.webp) und [Under Relief](under-relief.webp). Die aktuelle Probe verwendet jam/spiel bei 7af159a. Gegenüber 4849881 haben sich nur zwei A1-Markierungen geändert. Die drei Kartenbilder sind bytegleich geblieben. Zur Wiederholung die JSON-Datei als erstes Argument an das Skript übergeben. Python braucht NumPy, Pillow und SciPy. Die Ausgabe landet neben dem Skript.

Die Draufsicht nimmt die Oberseiten der Bauteile einschließlich Drehung und Neigung. Die Höhe bestimmt die Überdeckung. Die Außenansicht enthält Kuppel, Dachtreppe und Terrasse. Im Erdgeschoss sind Decken, Galerie, Außenflächen und hohe Türstürze ausgeblendet. Unter der Halle sind nur die Räume des Nests sichtbar. Die Windungen des Schachts überdecken sich in dieser vereinfachten Projektion. Das ist noch kein Bild der fertigen Umgebung und keine Aussage über aktuell passierbare Türen.

| Ausschnitt | Linke obere Ecke in Metern (Ost, Nord) | Breite × Höhe | Pixel pro Meter |
| --- | --- | --- | ---: |
| Posten mit Landedeck und separates Erdgeschoss | −100, +240 | 190 × 330 m | 10 |
| Nest | −100, +20 | 120 × 80 m | 20 |

## Einbau in die Spieloberfläche

[ebenen.json](ebenen.json) wird mit den Bildern erzeugt. Die Datei enthält die drei Ausschnitte, die vorläufigen Durchmesser und die Zuordnung aller 20 Bereiche mit Boden oder Rampe im geprüften Rohbau. Die Bildnamen bezeichnen die Quelldateien. Beim Import die Bilder als Texturen einbinden. Der Browser und der Höhenregler gehören zur Vorschau.

- In `OutpostGraybox::AddBoxComponent` die vorhandene `Box.Zone` am Bauteil verfügbar machen. Auf dem jeweiligen Client den Boden der eigenen Figur auswerten. Bei unklarem Kontakt die bisherige Ansicht halten. Die bewegliche Aufzugskabine beim Austritt dem Zielgeschoss übergeben.
- Für beide Karten denselben Ort, dieselbe Blickrichtung und dieselbe Ebene nutzen. Die Bildposition in Anteilen der Breite und Höhe ist je Achse `(PositionXYcm - originXYcm) / sizeXYcm`. Die Zahlen sind schon in Unreal-Koordinaten. Y hier kein zweites Mal spiegeln. Außerhalb des Bilds keine Randpixel wiederholen.
- Prüffall an derselben Stelle in Unreal-Zentimetern bei X = −200 und Y = 1500. Fußhöhe +2400 gehört zum Dach, 0 zur Halle und −2600 zum Nest. Vom Vorplatz über die Tür in die Eingangshalle muss die Anzeige auch ohne Höhenänderung wechseln. Rückweg, Aufzug und Mausrad in beide Richtungen prüfen.
- Der Rohbau fasst die Galerie mit der Halle zusammen. Aufgang und oberer Durchgang sind im Erdgeschossbild ausgeblendet. Für diese Wege und den gewundenen Schacht sind noch getrennte Aufnahmen nötig. Der Berg und sein Stollen sind ein Beispiel für dasselbe Verhalten im späteren Gelände.

## Wenn die Welt gebaut ist

1. In Unreal die fertige, unbewegte Welt senkrecht von oben ohne perspektivische Verzerrung aufnehmen. Norden bleibt oben. Den Ursprung unter der Spindel beibehalten. Aus Unreal-Zentimetern werden Kartenmeter durch Teilen von X und Y durch 100. Bildschirm-Y wächst nach Süden. Die Position eines Punkts in einem Bild ergibt sich aus dem Abstand zur linken oberen Ecke mal Pixel pro Meter.
2. Je Boden die sichtbaren Räume aufnehmen. Dächer, Decken und Baumkronen ausblenden, wo sie begehbare Flächen verdecken. Gelände, Ufer, Straßen, Mauern und dauerhafte Hindernisse bleiben an ihrer echten Stelle. Schacht, Galerie und Dach getrennt behandeln. An einem Wechsel zwischen Ebenen den nächsten Zugang markieren.
3. Aus denselben Aufnahmen verkleinerte Fassungen für die Ferne erzeugen. Nur die benötigten Ausschnitte laden, bei Maßstabswechseln den Bildausschnitt beibehalten und Details einblenden. Für den Planeten reichen fern der Insel die großen Küsten. Keine laufende zweite Kamera pro Spieler vorsehen.
4. Die Minimap schneidet um die aktuelle Position aus demselben Material aus. Form und Platzierung folgen dem [Interface](../interface/entscheidungen.md). Norden bleibt oben, der Pfeil dreht sich. Standort, Zielraute, Türen, Aufzug und Entdeckungsstand werden separat im Spiel aktualisiert. Ein Klick auf die Minimap öffnet die große Karte am Spielort.
5. Im Spiel die Übereinstimmung an der Kapselluke, dem Nordtor, der Spindel und dem Aufzug prüfen. Den Weg vom Deck durch die Halle bis unter den Hof testen, besonders Stockwerkswechsel und gesperrte Wege. Diese Prüfung und die endgültigen Aufnahmen stehen noch aus.

Die frühere Illustration und ihre Beispielwege sind verworfen. Die folgenden Quellen dokumentieren den damaligen Vergleich.

### Vergleich vom 01.01.2027

| Angesehene Quelle | Schluss für Clemency |
| --- | --- |
| [World of Warcraft, Karte von Elwynn](https://www.wowhead.com/zone=12/elwynn-forest) | Große Orte durch Gebäude und Gelände erkennbar machen, Texte auf ruhigere Flächen setzen |
| [Guild Wars, lokale Karte](https://wiki.guildwars.com/wiki/World_Map) und [Guild Wars 2, Weltkarte](https://wiki.guildwars2.com/wiki/Map) | Zwischen Übersicht und Ausschnitt wechseln, beim Vergrößern verschieben. Wasser, Fels und Bewuchs zeigen den Verlauf einer Region |
| [Silver Palace, Spielausschnitt im Bounty-Writ-Guide](https://www.silverpalacebuild.com/events/bounty-writ) | Straßen und Gebäude auf der Nahkarte klar trennen, ausführliche Hinweise erst nach Auswahl anzeigen. Der Guide stammt von einer Fanseite |
| [Final Fantasy XIV, offizielle Erklärung der Minimap](https://na.finalfantasyxiv.com/uiguide/know/know-hud/hud-name.html) | Die kleine Karte öffnet die große Karte. Der Standort und das aktuelle Ziel bleiben die wichtigsten Zeichen |

Keine fremde Spielgrafik wurde in die Vorschau oder die Bildanfrage übernommen.
