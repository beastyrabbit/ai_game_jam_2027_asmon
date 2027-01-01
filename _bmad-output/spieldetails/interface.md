# Interface: Anforderungen

Stand 2027-01-01. Grundlage für den Thread Interface-Design. Hier steht, was da sein muss, nicht wie es aussieht. Kennzeichnung wie im [Game-Design](game-design.md).

## Vorgaben des Users

- Typisches MMORPG-Interface. Was World of Warcraft, Guild Wars und Final Fantasy standardmäßig haben, erwarten die Spieler, und wir übernehmen es im Großen und Ganzen.
- Eigenes Design. Das Aussehen klärt ein eigener Thread.
- Ein Standard-Interface, das man frei verschieben und anpassen kann.
- Questanzeige, Quests auf Karte und Minimap, Charakterfenster.
- Hauptmenü und Escape-Menü gehören dazu und sollen vollständig entworfen werden.
- Nicht grell, nicht starr, keine Pop-up-Flut, keine Textwände. Man weiß immer, wohin man muss.
- Einstellungen mindestens für Unschärfe und V-Sync.

Übernommen werden Aufbau und Funktionen. Symbole, Rahmen, Schriften und Grafiken sind eigene. Das verlangen auch die Jam-Regeln.

## Was die drei Vorbilder haben

| Element | WoW | Guild Wars 2 | Final Fantasy XIV | Wir |
| --- | --- | --- | --- | --- |
| Leben und Energie | Ja | Ja, Mitte unten | Ja | Ja |
| Fähigkeitenleiste | Bis zu 8 | 10 Plätze, Mitte unten | Bis zu 10 | Eine je Waffensatz, 9 Plätze |
| Eigene Klassenanzeige | Je nach Klasse | Ja | Ja | Waffenfähigkeit mit 3 Ladungen |
| Waffenwechsel | – | Ja | – | Ja |
| Ziel: Name und Leben | Ja | Ja | Ja | Ja |
| Zustände | Ja | Ja | Ja | Ja |
| Minimap | Ja | Ja | Ja | Ja |
| Questanzeige | Ja | Ja | Ja | Ja |
| Gruppe | Ja | Ja | Ja | Ja |
| Chat | Ja | Ja | Ja | Ja |
| Erfahrungsleiste | Ja | Ja | Ja | Ja |
| Menüleiste | Ja | Ja | Ja | Ja |
| Verschiebbar | Ja, eigener Modus | Teilweise | Ja, eigener Modus | Ja, eigener Modus |

Quellen, als Suchauszug gelesen: [WoW: Edit Mode](https://warcraft.wiki.gg/wiki/Edit_Mode), [Guild Wars 2: Graphical user interface](https://wiki.guildwars2.com/wiki/Graphical_user_interface), [Final Fantasy XIV: Parts of the HUD](https://na.finalfantasyxiv.com/uiguide/know/know-hud/hud-name.html) und [/hud](https://na.finalfantasyxiv.com/lodestone/playguide/db/text_command/be2b72ee3f6/). Einzelne Angaben zu Klassenanzeige und Gruppe stammen aus allgemeinem Wissen.

## Auf dem Bildschirm

Standardplätze: [Thread]. Die Mitte bleibt frei, weil dort geschossen wird.

| Ort | Element | Kern |
| --- | --- | --- |
| Mitte | Fadenkreuz je Waffe, Trefferanzeige, Richtung von Schaden | Ja |
| Unten Mitte | Leben, Fähigkeitenleiste, Ladungen, Ausweichen | Ja |
| Unten rechts | Munition, aktive Waffe, zweiter Waffensatz, Seele der Waffe | Ja |
| Unten ganz | Schmale Erfahrungsleiste | Später |
| Oben Mitte | Zielname und Leben, bei Bossen groß mit Phase und angekündigtem Angriff | Ja |
| Oben rechts | Minimap mit Questzielen | Ja |
| Rechts | Questanzeige mit höchstens drei aktiven Quests | Ja |
| Oben links | Eigene Zustände | Ja |
| Links | Gruppe und KI-Begleiter | Später |
| Unten links | Chat, abschaltbar | Später |
| Rand unten rechts | Menüleiste mit Symbolen | Ja |

Zusätzlich im Spiel selbst: Namen über Figuren, Zeichen über Auftraggebern, Markierung des Questziels, Schadenszahlen (abschaltbar), Bodenmarkierungen, Untertitel, kurze Meldungen zu Beute und Aufstieg.

## Fenster

| Fenster | Inhalt | Kern |
| --- | --- | --- |
| Charakter | Ausrüstung, beide Waffensätze, Werte, Klasse und Unterklasse | Ja |
| Tasche | Beute, Vergleich mit Angelegtem, Schredder-Markierung | Ja |
| Waffe | Seele, Abschüsse bis zur nächsten Stufe, Zusatzwerte | Ja |
| Questbuch | Hauptquests, Nebenquests, kurze Texte | Ja |
| Karte | Region, Gebiete, Quests, später der ganze Planet | Ja |
| Fähigkeiten | Leiste belegen, Kombos ansehen | Später |
| Skilltree | Großer Baum von außen nach innen | Später |
| Berufe | Rezepte, Material, Verzeichnis der Analyse | Später |
| Gespräch | Höchstens drei kurze Sätze, Nachfragen möglich | Ja |
| Händler, Priester, Werkbank | Kaufen, segnen, verbessern, bauen | Später |
| Gruppe und Dungeon | Einladen, Schwierigkeit wählen, allein mit Begleitern starten | Später |
| Freunde | Liste, Flüstern | Später |

## Menüs

| Menü | Inhalt | Kern |
| --- | --- | --- |
| Hauptmenü | Spielen, Einstellungen, Mitwirkende, Beenden. Kein Konto nötig | Ja |
| Figur erstellen | Name und Aussehen, kurz | Ja, sehr einfach |
| Escape-Menü | Weiter, Einstellungen, Interface anpassen, Feststecken lösen, Hauptmenü, Beenden | Ja |
| Einstellungen | Siehe unten | Ja |
| Tod | Was einen getötet hat, neu einsteigen | Ja |
| Ende | Abschluss, Ausblick, Mitwirkende | Ja |

**Einstellungen:** Auflösung, Vollbild, Bildrate, V-Sync, Unschärfe, Kamerawackeln, Sichtfeld, Qualität, Lautstärken getrennt, Maus, alle Tasten, Interfacegröße, Untertitel, Farben für Farbschwäche, weniger Blitze, Effekte bei Treffern (voll oder reduziert). Dazu ein Streammodus, der Namen und Chat anderer Spieler ausblendet.

## Anpassen

[Thread]

- Eigener Modus: Elemente ziehen, Größe und Durchsichtigkeit ändern, ausblenden, zurücksetzen.
- Mehrere Anordnungen speichern.
- Jedes Element kann wahlweise nur im Kampf oder nur außerhalb erscheinen. Voreinstellung: alles sichtbar, wie man es von MMORPGs kennt.

## Für den Design-Thread

- Der Stil soll zum Cult of the First Engine und zum Plakatstil passen: Siegel, Gravuren, abgenutztes Metall, kräftige Farben sparsam. Nicht nach Warhammer oder einem der drei Vorbilder aussehen.
- Vorhandenes Bildmaterial und Zeichen stehen in `_bmad-output/concept-art-titel/`.
- Die Anzeige muss in 1080p und im Stream gut lesbar sein.
- Zuerst alles mit "Kern: Ja" entwerfen, dann Skilltree und Berufe.
- Fähigkeiten, Waffen und Seltenheitsstufen müssen auf einen Blick unterscheidbar sein, nicht nur an der Farbe.
- Prüfen am echten Spielbild: dunkles Nest, heller Dschungel, volles Gedränge.
