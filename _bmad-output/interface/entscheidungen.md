# Interface: Entscheidungen

Stand 2027-01-01. Grundlage: [Anforderungen](../spieldetails/interface.md). Kennzeichnung wie im [Game-Design](../spieldetails/game-design.md): [User] hat der User entschieden, [Thread] hat dieser Thread festgelegt und ist jederzeit änderbar.


> Bilder und Vorschauen der verworfenen ersten Runden (kampf, konzepte, baukasten, munition, ruecken) liegen nur lokal, damit das Repo klein bleibt. Links dorthin gehen im Repo ins Leere.

## Vorgaben

- Typisches MMORPG-Interface mit eigenem Design, frei verschiebbar. [User]
- Nicht grell, keine Pop-up-Flut, keine Textwände. Man weiß immer, wohin man muss. [User]

## Runde 1: Bildschirm im Kampf

- Drei Stilrichtungen mit gleichem Aufbau und gleichem Inhalt. So entscheidet nur der Stil. [Thread]
- Geprüft wird jede Richtung auf zwei Spielbildern: heller Dschungel und dunkles Nest. [Thread]
- Freie Mitte bei 1920 x 1080: etwa 520 bis 1400 waagerecht und 230 bis 800 senkrecht. Dort stehen nur Fadenkreuz, Treffer, Schadensrichtung, Schadenszahlen und Gegnernamen. [Thread]
- Kleinste Schrift: 18 Pixel für alles Wichtige, sonst mindestens 16. [Thread]
- Seltenheit, gute und schlechte Zustände und Kartenzeichen unterscheiden sich immer auch in der Form. [Thread]
- Ein Logo kommt im Kampfbildschirm nicht vor. [Thread]

- Echte Namen und Werte in den Entwürfen: Region The Lenience, Dschungel als Post Relief während der großen Welle, Nest als Under Relief. Waffen nach [waffen.md](../spieldetails/waffen.md). [Thread]

- Zur Wahl stehen A Service Plate, B Standing Orders und C Brass Sight. Beschreibung, Farben, Schriften und Messwerte: [richtungen.md](kampf/richtungen.md), zum Umschalten: [vorschau.html](kampf/vorschau.html).
- Empfehlung: A als Grundlage, dazu aus B die helle Papierkarte für Ansagen des Bosses. [Vorschlag]

**Rückmeldung des Users am 2027-01-01:** Insgesamt nicht schlecht, aber etwas überladen und einander zu ähnlich. Gewünscht sind ein Council mit Vergleich zu anderen Interfaces, ein Blick auf WoW-Mods und fünf neue Beispiele. Leben könnte wie in Diablo sichtbar leerlaufen. Munition soll man eher grob sehen als genau ablesen.

## Runde 2: fünf Aufbauten

Zum Umschalten: [vorschau.html](konzepte/vorschau.html). Bilder in 1920 x 1080: [bilder](konzepte/bilder/). Ergebnis des Councils: [council-runde-1.md](konzepte/council-runde-1.md).

| Nr. | Aufbau | Leben | Munition |
| --- | --- | --- | --- |
| 1 | Zwei Marken: ein Block unten in der Mitte | Helle Emaille platzt von einer Stahlmarke ab | Gestapelte Patronen hinter einem Sichtfenster |
| 2 | Um das Visier: Bögen um die Mitte | Linker Bogen | Patronen auf dem rechten Bogen |
| 3 | Am Soldaten: Anzeigen neben Figur und Waffe | Fünf Panzerplatten brechen weg | Hängender Gurt wird kürzer |
| 4 | Kessel und Trommel: untere Ecken, Mitte unten leer | Achteckiger Kessel läuft leer | Patronenkranz leert sich im Kreis |
| 5 | Bodenlinie: ein flaches Band am unteren Rand | Band läuft zur Mitte hin leer | Patronen liegen im Band |

Gemeinsame Regeln aller fünf, [Vorschlag] bis zur Auswahl:

- **Kampf und Ruhe:** Im Kampf bleiben nur Leben, Munition, Fähigkeiten, Zustände, Karte und ein Questziel. Chat, ganzer Trupp, weitere Quests, Erfahrung, Waffenname und Menüsymbole erscheinen in Ruhe oder auf Tastendruck. Das ändert die bisherige Voreinstellung "alles sichtbar".
- Zahlen für Leben und Munition sind aus und lassen sich in den Einstellungen einschalten. Unter 35 Prozent Leben erscheint die Zahl immer.
- Die letzten Schüsse sehen anders aus. Kurz vor leer erscheint eine Warnung direkt unter dem Fadenkreuz.
- Ersatzmunition sind kleine Magazine oder Kisten statt einer Zahl.
- Vom Trupp sieht man im Kampf nur, wer verletzt oder gefallen ist.
- Gegner haben Name und Leben nur noch über dem Kopf. Oben in der Mitte steht allein der Boss.
- Die helle Papierkarte für Boss-Ansagen bleibt.
- Die Goldnaht gehört nur der Seele der Waffe.

**Entscheidung des Users am 2027-01-01:**

- Aufbau 2 (Um das Visier) entfällt, weil die Figur nicht in der Mitte steht. [User]
- Aufbau 1, 3, 4 und 5 kommen als Optionen ins Spiel. Der Spieler mischt sie, wie er möchte. [User]
- Aufbau 3 zeigt Leben und Munition direkt auf der Figur, nach dem Prinzip von Dead Space. [User]
- Die Fähigkeitenleiste reicht vielleicht nicht aus und wird überarbeitet. [User]
- Nicht jede Patrone einzeln zeigen, lieber stilisiert. Es muss auch mit 300 Schuss gehen. [User]

## Runde 3: Baukasten

Zum Mischen: [vorschau.html](baukasten/vorschau.html). Bilder: [bilder](baukasten/bilder/).

| Baustein | Auswahl |
| --- | --- |
| Leben | Marke, auf dem Rücken, Kessel, Band |
| Munition | Marke, an der Waffe, Trommel, Band |
| Fähigkeiten | Reihe 1 bis 9, kompakt mit einem Kombofeld, Block 3 x 3 |

- **Munition:** Höchstens zehn Zeichen, egal wie groß das Magazin ist. Bis zehn Schuss ist jedes Zeichen eine echte Patrone, darüber steht jedes für ein Zehntel. Alternative: eine einzige Fläche, die sich leert. [Vorschlag]
- **Auf der Figur:** Fünf breite Lampen in der Rückenplatte zeigen das Leben, ein Leuchtschlitz in der Waffe die Munition. Kein Nachbau der Anzeige aus Dead Space: breite Querlampen statt einer leuchtenden Wirbelsäule, keine schwebende Zahl. [Thread]
- Verdeckt Zoom oder Umgebung die Figur, erscheint die zuletzt gewählte flache Anzeige. Im Entwurf noch nicht gezeigt. [Vorschlag]
- **Fähigkeiten:** Plätze 1 bis 9 bleiben fest. Gruppen: Kombo 1 bis 3, Waffe und Heilung 4 und 5, freie 6 bis 8, große Fähigkeit 9. Jeder Waffensatz hat seine eigene Leiste, zusammen also bis zu 18 Fähigkeiten. [Vorschlag]
- Voreinstellung: Aufbau 1 mit der Reihe 1 bis 9. [Vorschlag]
- Für 3D: Rückenplatte und jede Waffe brauchen eine eigene leuchtende Fläche, deren Füllung das Spiel steuert. [Thread]

**Geprüft:** 576 Kombinationen ohne Überschneidung der geprüften Anzeigen. Nicht geprüft: Bewegung im echten Spiel und ein echter Stream.

**Rückmeldung des Users am 2027-01-01:**

- Patronen, die langsam kürzer werden, sind verworfen. Gesucht ist eine andere Lösung, notfalls ganz ohne Kugeln. [User]
- Die fünf Lampen auf dem Rücken sind zu einfach. Gewünscht ist mehr Fantasie. [User]

## Runde 4: Munition und Rücken

**Munition**, zum Ausprobieren: [vorschau.html](munition/vorschau.html)

| Idee | Was bei jedem Schuss passiert |
| --- | --- |
| A Zeiger | Zeiger zuckt und fällt wie bei einer Tankuhr, ohne Kugeln |
| B Laufender Gurt | Ganze Patronen rücken eine Stelle weiter, eine Hülse fliegt heraus. Ein schmaler Streifen zeigt den ganzen Vorrat |
| C Füllstand | Block mit harter Kante, das Verschossene leuchtet kurz nach, ohne Kugeln |

Regel für alle: Eine Patrone ist ganz da oder weg, sie schrumpft nie. [User, Umsetzung: Thread]

**Leben auf dem Rücken**, zum Ausprobieren: [vorschau.html](ruecken/vorschau.html)

| Idee | Was bei Schaden passiert |
| --- | --- |
| A Zeichen | Das Zeichen des Cult mit Flamme. Die Strahlen verlöschen von oben nach unten, die Flamme wird kleiner |
| B Kleine Maschine | Ein Läufer dreht sich, solange man lebt. Er wird langsamer und stottert, der Ring verlöscht |
| C Kolben | Sechs Kolben arbeiten wie Rippen und fallen von oben nach unten aus |

- Alle drei werfen Licht auf die Rüstung, bei Treffern fliegen Funken. Unter 35 Prozent Leben wird das Licht rot und es raucht. [Thread]
- Empfehlung: Kleine Maschine auf dem Rücken, Zeiger oder laufender Gurt für die Munition. [Vorschlag]

**Rückmeldung des Users am 2027-01-01:** Zeichen A mit der kleiner werdenden Flamme gefällt ihm ziemlich gut, die Füllstände sind okay. Insgesamt ist noch Luft nach oben. Gewünscht sind mehr Anregungen aus anderen Shootern und fertige Teile, die wir benutzen dürfen. [User]

## Runde 5: gemalte Anzeigen mit echter Flamme

Zum Ausprobieren: [vorschau.html](anzeigen/vorschau.html)

| Anzeige | Wofür | Verhalten |
| --- | --- | --- |
| Zeichen | Leben | Strahlen verlöschen von oben nach unten, die Flamme in den Händen wird kleiner |
| Laterne | Leben | Flamme hinter Panzerglas, jeder Treffer macht einen Sprung ins Glas |
| Glutkammer | Munition | Flüssige Glut sinkt und schwappt bei jedem Schuss |
| Turbine | Munition | Dreht beim Feuern hoch und glüht, zwölf Lampen gehen nacheinander aus |

- Jede Anzeige geht an der Figur oder unten am Bildschirm. Damit passt sie in den Baukasten. [Thread]
- Technik: je ein Bild mit und ohne Leuchten, dazu Masken, eine Flammen-Bildfolge und Funken. Alle Teile zusammen sind im Entwurf unter 1 MB groß, in Unreal noch nicht gemessen. [Thread]
- Aus anderen Spielen übernehmen wir nur Prinzipien, keine Grafiken: Leben auf dem Rücken (Dead Space), sichtbarer Vorrat an der Waffe (Metro 2033). Die Jam-Regeln verbieten fremdes Material aus Spielen. [Thread]
- Empfehlung: Zeichen und Glutkammer als Voreinstellung. [Vorschlag]

**Entscheidung des Users am 2027-01-01:** Zeichen, Laterne, Glutkammer und Turbine kommen alle in den Baukasten. [User]

## Runde 6: Baukasten im gemalten Stil

Maßgeblich ab jetzt: [vorschau.html](baukasten-gemalt/vorschau.html). Bilder: [bilder](baukasten-gemalt/bilder/). Er ersetzt den Baukasten aus Runde 3.

| Baustein | Auswahl |
| --- | --- |
| Leben | Zeichen oder Laterne, je auf dem Rücken oder unten links. Dazu Marke, Kessel, Band |
| Munition | Glutkammer an der Waffe oder unten rechts. Dazu Marke, Ring, Band |
| Fähigkeiten | Reihe 1 bis 9, kompakt, Block 3 x 3 |

- Sechs Vorlagen: Am Soldaten, Feuer unten, Laterne unten, Zwei Marken, Kessel und Ring, Bodenlinie. Dazu eigene Mischungen. [Thread]
- Fähigkeiten, Karte, Bossleiste und Waffenschilder haben jetzt gemalte Rahmen aus Stahl und Messing. Die Papierkarte für Boss-Ansagen bleibt. [Thread]
- Die fünf Lampen auf dem Rücken und die schrumpfenden Patronen sind entfernt. Munition ist überall Glut, auch in Marke, Ring und Band. [Thread]
- Der Kessel ist dunkelrot, damit man Leben nicht mit Munition verwechselt. [Thread]
- Voreinstellung: Am Soldaten. [Vorschlag]
- Für Unreal: fünf Rahmen, die drei Anzeigen und die Flamme sind zusammen rund 0,5 MB WebP. In Unreal werden sie größer, das ist noch zu messen. Die Rahmen sind in neun Teile zerlegbar und damit in jeder Größe nutzbar. [Thread]

**Geprüft:** alle 1680 Kombinationen ohne Überschneidung der geprüften Anzeigen, Bedienung bei drei Breiten. Nicht geprüft: Bewegung im echten Spiel, echter Stream, Kontrast der neuen Füllungen gemessen.

**Entscheidung des Users am 2027-01-01:** Die Turbine gefällt ihm nicht und ist entfernt. Der übrige Kampfbildschirm bleibt erst einmal so. [User]

- Die Vorlage "Laterne und Turbine" heißt jetzt "Laterne unten" und benutzt die Glutkammer. [Thread]
- Voreinstellung bleibt Am Soldaten, der User hat nicht widersprochen. [Vorschlag]

## Vorgemerkt für die nächsten Schritte

Von Main am 2027-01-01, Quelle: [welt.md](../spieldetails/welt.md).

- Karte, Minimap und Questanzeige benutzen die Namen Soft Landing, Post Relief, Gratitude Road, The Restful Mire, Mount Courtesy und Under Relief.
- Beim Betreten eines Gebiets erscheint der Name drei Sekunden groß wie auf einem Plakat. Im Kampf erscheint er erst danach.
- Unbekannte Gebiete zeigen auf der Karte nur den Umriss und den Vermerk "Status: fine".
- Neue Einstellung "Effekte bei Treffern": voll oder reduziert, siehe [waffen.md](../spieldetails/waffen.md).

Von Main am 2027-01-01, Quelle: [Titel und Logo](../concept-art-titel/entscheidungen.md), letzter Abschnitt.

- Haupt- und Escape-Menü entwirft dieser Thread.
- Hauptmenü: Hintergrund [relikt.webp](../concept-art-titel/relikt.webp), Schriftzug [titel-marken.png](../concept-art-titel/titel-marken.png), Spielsymbol [zeichen-11.png](../concept-art-titel/zeichen-11.png). Alle drei sind vorläufig und bleiben austauschbar.
- Im Hintergrund ist links Platz für Schriftzug und Menü, der Soldat steht rechts. Das dunkle Grün in Zeichen 11 ist auf dunklem Grund kaum zu sehen, dort braucht es eine helle Fassung oder eine helle Fläche. [Thread]
- Die Goldnaht steht für gebrochen, geflickt und wieder im Dienst. Im Kampf kommt sie je Stil höchstens einmal vor, am besten bei der Seele der Waffe. [Thread]
- Später, nicht im Kern: eigenes Fenster für gestickte Missionspatches als Erfolge. [Idee des Users] Gesperrte geben einen Ausblick und zählen nicht zum Fortschritt der Demo. [clemency-4.webp](../concept-art-titel/clemency-4.webp) gehört zum Abschluss der Demo, [abzeichen.html](../concept-art-titel/abzeichen.html) ist ein erster Entwurf.

## Runde 7: zwei minimalistische Entwürfe

**Rückmeldung des Users am 2027-01-01:** Es fehlt etwas super Cleanes. Gewünscht sind zwei zusätzliche, extra minimalistische Optionen. Die bisherigen sind spannend, aber nicht minimalistisch. Deshalb wird noch nichts davon eingebaut. [User] Als Anregung schickte er zwei Bildschirmfotos aus anderen Shootern mit flachen Waffenumrissen, dünnen Balken, Strichen für Schüsse und Zahlen. Sie liegen nicht im Repo.

Zum Ausprobieren: [vorschau.html](clean/vorschau.html). Bilder: [bilder](clean/bilder/).

| Entwurf | Aufbau |
| --- | --- |
| 1 Linie | Keine Flächen. Leben als Linie unten links, Waffe und Munition unten rechts, Fähigkeiten als reine Symbole in der Mitte |
| 2 Leiste | Ein flaches Feld unten in der Mitte. Seine Oberkante ist links das Leben, rechts die Munition |

- Nur Weiß, dazu Gold für den nächsten Schritt und das Ziel, Rot für Gefahr. Eine Schrift: Libre Franklin. [Thread]
- Munition als Zahl, als Striche oder beides. Bis 40 Schuss ist jeder Strich ein Schuss, darüber wird es eine durchgehende Linie. Ein Strich ist da oder weg. [Thread]
- Kein Metall, keine Texturen. Waffenumrisse sind selbst gezeichnet. [Thread]
- Nur Prinzipien übernommen, keine Symbole oder Formen aus den Vorbildern. Eines davon sieht nach Helldivers 2 aus, deshalb keine eckigen Klammern, keine farbigen Kürzel und keine Streifen in leeren Balken. [Thread]

**Entscheidung des Users am 2027-01-01:** Passt, kann so bleiben. Linie und Leiste kommen beide als Auswahl ins Spiel, neue Spieler starten mit Linie. [User]

Damit steht der Kampfbildschirm. Zur Auswahl:

1. Linie (Voreinstellung) und Leiste, jeweils als fester Entwurf mit Munition als Zahl, Striche oder beides
2. Die gemalten Anzeigen aus Runde 6, frei mischbar, mit sechs Vorlagen

Das ersetzt die frühere Voreinstellung "Am Soldaten". Bei Linie und Leiste ist die Munitionszahl an, abweichend von Runde 2. [Thread]

## Menüs, angefangen

[vorschau.html](menue/vorschau.html): Hauptmenü, Escape-Menü, Einstellungen und Mitwirkende zum Durchklicken, im gemalten Stil. Bilder: [bilder](menue/bilder/).

- Eine Liste links, in beiden Menüs und den Einstellungen gleich. Rechts bleibt das Bild frei. [Thread]
- Rückfragen klappen in der Liste auf, es gibt kein zweites Fenster. [Thread]
- Die gemalte Platte zeigt nur, was gerade gewählt ist. [Thread]
- Im Escape-Menü läuft das Spiel sichtbar weiter, weil es online ist. [Vorschlag]
- Einstellungen: Display, Sound, Controls, Interface, Comfort. Jede Änderung gilt sofort. [Thread]
- Titelbild, Schriftzug und Zeichen sind einzelne Dateien und austauschbar. [Thread]

**Entscheidung des Users am 2027-01-01:**

- Die Menüs bleiben im gemalten Stil. Escape-Menü und Startmenü passen. [User]
- Das Spiel lässt sich nicht pausieren, weil es ein MMORPG ist. [User]
- Die Erkennungsmarken im Hauptmenü sollen sich bewegen. [User]
- Controller werden unterstützt. [User]
- Sprachausgabe auf Deutsch und Englisch. Untertitel auf jeden Fall auf Deutsch und Englisch, dazu etwa die 17 häufigsten Sprachen. [User]

**Umsetzung:**

- Die Marken pendeln einzeln an ihren Ketten, stoßen aneinander und lassen sich mit der Maus anstoßen. Der Schriftzug steht still. Dafür nutzt das Menü [dch-schrift.png](../concept-art-titel/dch-schrift.png), [intakt.webp](../concept-art-titel/intakt.webp) und [stahl-dch-5.webp](../concept-art-titel/stahl-dch-5.webp) statt titel-marken.png. Wer weniger Bewegung eingestellt hat, sieht sie still. [Thread]
- Neuer Bereich Language: Stimmen Englisch oder Deutsch, Untertitel an oder aus, Größe, eine gemeinsame Sprache für Text und Untertitel. Beim ersten Start gilt die Systemsprache, sonst Englisch. [Thread]
- Die 17 Sprachen sind die häufigsten auf Steam im November 2026, [Quelle](https://store.steampowered.com/hwsurvey/): Englisch, Chinesisch vereinfacht, Russisch, Spanisch (Spanien), Portugiesisch (Brasilien), Deutsch, Französisch, Japanisch, Polnisch, Koreanisch, Türkisch, Chinesisch traditionell, Spanisch (Lateinamerika), Thai, Ukrainisch, Italienisch, Tschechisch. [Thread]
- Übersetzt sind bisher nur die 16 Wörter der Menülisten, von KI und ungeprüft: [sprachen.js](menue/sprachen.js). Alle passen in die Platte.
- Anzeigen wechseln automatisch zwischen Tasten und Knöpfen, je nachdem was man zuletzt benutzt hat. Alles ist umbelegbar. [Thread]

| Controller | Aktion |
| --- | --- |
| RT, LT | Schießen, Zielen |
| RB | Nächster Kombo-Schritt, also 1 bis 3 auf einem Knopf |
| A, B, X, Y | Springen, Ausweichen, Nachladen (halten: benutzen), Waffensatz wechseln |
| LB halten und X, A, B, Y, RB | Fähigkeiten 4 bis 8 |
| L3 und R3 | Fähigkeit 9 |
| Steuerkreuz | links Pistole, hoch alles zeigen, runter Quests, rechts Tasche |

Belegung: [Vorschlag]. Das Prinzip "Schultertaste halten, dann Knopf" kommt aus Final Fantasy XIV.

**Offen, betrifft andere Themen:**

- Zielhilfe mit Controller: Vorschlag "leicht", also nur langsamer über Gegnern. Das Game-Design schließt automatisches Anvisieren aus.
- Zwei Sprachfassungen teilen sich die 40 MB für Ton.
- Schriften für Chinesisch, Japanisch, Koreanisch und Thai sind vollständig viel zu groß für die 10 MB. Nur die benutzten Zeichen einbetten. Namen und Chat anderer Spieler brauchen eine Ersatzschrift.
- Übersetzungen aller Texte und Prüfung durch Menschen, die die Sprache sprechen.
- Ob Tabula Rasa Controller unterstützte, ließ sich nicht belegen.

## Charakter, Tasche und Waffe

Übergabe an Main am 2027-01-01 erledigt: Kampfbildschirm, Menüs, Controller, Sprachen.

Zum Ausprobieren: [vorschau.html](ausruestung/vorschau.html). Bilder: [bilder](ausruestung/bilder/). Gemalter Stil wie die Menüs.

- Ein Bildschirm statt drei Fenster: links immer Figur, Werte und beide Waffensätze, rechts Tasche oder Waffe. C, B und ein Klick auf eine Waffe öffnen ihn an der passenden Stelle. [Thread]
- Anlegen: Knopf, Doppelklick oder Rechtsklick. Das alte Teil landet auf demselben Platz in der Tasche. [Thread]
- Vergleich: jeder Wert mit Pfeil und Zahl, besser nach oben, schlechter nach unten. In der Tasche zeigt ein kleiner Pfeil, was insgesamt besser ist, bei Waffen nur innerhalb derselben Art. [Thread]
- Klasse und Rüstungsgewicht oben ändern sich sofort mit der Ausrüstung. Das häufigste Gewicht zählt. [Vorschlag]
- Graues kann man für den Schredder vormerken, Beseeltes für Ovid. [Thread, nach Game-Design]
- Waffe: alle sechs Seelenstufen als Form, Name und Zahl, die Goldnaht wächst bis zur nächsten Stufe. Nach einem Aufstieg wählt man einen von drei Zusatzwerten. Ein goldenes Zeichen am Reiter erinnert daran, es gibt kein Pop-up. [Thread]
- Im Kampf: roter Rand und Hinweis, weil das Spiel weiterläuft. Ansehen geht, Wechseln nicht. [Thread]
- Annahmen dieses Threads, im Game-Design nicht festgelegt: fünf Rüstungsplätze (Helm, Brust, Handschuhe, Beine, Stiefel), 32 Taschenplätze, keine Plätze für Zusatzteile und Geräte. Alle Werte und neuen Gegenstandsnamen sind Platzhalter. [Vorschlag]
- Spare links ist aus [trupp-06.png](../concept-art-figuren/trupp-06.png) freigestellt und nur Platzhalter. Im Spiel steht dort die echte 3D-Figur mit der angelegten Ausrüstung. Symbole sind selbst gezeichnete Umrisse.

**Rückmeldung des Users am 2027-01-01:** Gefällt ihm überhaupt nicht, weder Tasche noch Charakter. Komplett neu, mit anderen MMORPGs als Grundlage. Dieser Entwurf ist verworfen. [User]

## Charakter und Tasche, zweite Fassung

Zum Ausprobieren: [vorschau.html](ausruestung-2/vorschau.html). Bilder: [bilder](ausruestung-2/bilder/). Ersetzt den Entwurf darüber.

| Angesehen | Übernommenes Prinzip |
| --- | --- |
| [World of Warcraft](https://warcraft.wiki.gg/wiki/Character_info) | Gemalte Gegenstände, Plätze direkt neben der Figur, eine Gesamtzahl für die Ausrüstung |
| [Guild Wars 2](https://wiki.guildwars2.com/wiki/Equipment) | Tasche und Figur in einem Bild, beide Waffensätze sichtbar |
| [Destiny 2](https://newlightdestiny.weebly.com/character-screen--inventory.html) | Große Figur ohne Fenster darum, Werte erst beim Zeigen auf einen Gegenstand, eigene Ansicht für die Waffe |

Übernommen sind nur Prinzipien, keine Grafiken. Die Bilder der Vorbilder liegen nicht im Repo.

- **Eigen:** Die Figur steht im Licht in einer Waffenkammer in der Ruine. Die Tasche ist eine offene Feldkiste. [Thread]
- Waffen belegen zwei Plätze, alles andere einen. Die Kiste hat 36 Plätze. [Vorschlag]
- Farbe und Form zeigen die Seelenstufe, die Zahl das Level, ein grüner Pfeil heißt besser als das Angelegte. [Thread]
- Anlegen mit Rechtsklick, Doppelklick, Ziehen oder Knopf. Der passende Platz an der Figur leuchtet auf. [Thread]
- Zusatzwerte aus der Seele stehen in Gold. [Thread]
- "Power" ist ein Platzhalter: Mittel aus Level und Seelenstufe aller angelegten Dinge. Ob es so eine Zahl gibt, entscheidet das Game-Design. [Vorschlag]
- Waffe ansehen: eigene Ansicht über den ganzen Bildschirm. Patience zeigt dort vorläufig das Titelbild. [Thread]
- Im Kampf ist das Wechseln gesperrt, der Rand wird rot. [Thread]
- Im Spiel: echte 3D-Figur mit der angelegten Ausrüstung auf der Bühne. Die Bilder der Gegenstände später aus den 3D-Modellen rendern. [Vorschlag]
- **Platzhalter:** Die sechs Waffenbilder sind aus Formen gerechnet, weil der Bildgenerator den Waffenbogen ablehnte (HTTP 400, Grund nicht angegeben). Sie sind einfacher als der Rest und sollen ersetzt werden.

**Rückmeldung des Users am 2027-01-01:** [User]

- Gefällt deutlich besser. Im MMORPG darf es aber kein ganzer Bildschirm sein, sondern einzelne Fenster: Tasche mit B, Figur mit C. Dort tauscht man die Sachen aus.
- Mehr Plätze als fünf Rüstungsteile und Waffen: Insignien, Erkennungsmarken, Nachtsichtgerät und Ähnliches, etwa vier zusätzliche.
- Die Tasche ist vorerst praktisch unendlich und lässt sich rollen.

## Figur und Tasche als Fenster, dritte Fassung

Maßgeblich: [vorschau.html](fenster/vorschau.html). Bilder: [bilder](fenster/bilder/). Das Aussehen der zweiten Fassung bleibt.

- Drei Fenster über dem laufenden Spiel: Figur (C), Tasche (B), Waffe (F). Jedes lässt sich verschieben und einzeln schließen, Esc schließt das oberste. Lebensanzeige, Karte und Questziel bleiben in der Grundstellung frei. [User, Plätze und F: Thread]
- **Vier neue Plätze:** Dog tags, Insignia, Goggles, Device. [User: Marken, Insignien, Nachtsichtgerät. Gerät als vierter Platz: Vorschlag, nach berufe.md, wo Geräte einen eigenen Platz haben]
- Marken und Insignien geben Werte. Brillen und Geräte können etwas: im Dunkeln sehen, Sporen abhalten, Licht, Ablenkung, Nachschub. [Vorschlag]
- Ein Klick auf einen Platz an der Figur zeigt in der Tasche nur, was dort hineinpasst. [Thread]
- **Tasche ohne Boden:** keine Obergrenze, wird nach unten schwarz. Suche, fünf Gruppen und drei Sortierungen (Neuestes, Bestes, Art) halten sie übersichtlich. Neue Beute trägt eine goldene Raute. [User: unendlich und rollbar, Rest: Thread]
- Im Kampf lassen sich die Fenster öffnen, Wechseln ist gesperrt. [Thread]
- Controller: Steuerkreuz rechts öffnet die Tasche, LB und RB wechseln zwischen Figur und Tasche. [Vorschlag]

**Folgen für andere Themen:**

- Game-Design: neun Plätze plus Waffen, Regeln und Werte für die vier neuen Plätze, unbegrenzte Tasche.
- Kampfbildschirm: Gerät (G) und Brille (N) brauchen Tasten und je eine kleine Anzeige.
- Technik: Auch eine unendliche Tasche braucht auf dem Server eine hohe, unsichtbare Grenze.
- 3D: Brille, Marken und Insignien sollten an der Figur sichtbar sein.
- Das Abzeichen "Service Sun" erinnert an ein Zahnrad und braucht wegen der Abgrenzung zu Warhammer eine andere Form.

**Rückmeldung des Users am 2027-01-01:** [User]

- Der Figurbogen sieht ziemlich gut aus. Der dicke äußere Rahmen gefällt nicht.
- Gibt es keine zweite Pistole, gilt eine für beide Waffensätze.
- Ein Klick auf einen Platz zeigt nur passende Dinge: gefällt, so weiterverwenden.
- Die Tasche überzeugt noch nicht. Waffen dürfen mehr als zwei Felder belegen. Richtung Tarkov: Dinge drehen, dazu Boxen zum Sortieren.

## Tasche als Raster mit Boxen, vierte Fassung

Maßgeblich: [vorschau.html](fenster-2/vorschau.html). Bilder: [bilder](fenster-2/bilder/).

- Schmale dunkle Fenster mit feiner Messinglinie statt des dicken Rahmens. Die Feldkiste als Rahmen entfällt. [Thread]
- **Raster:** zehn Felder breit, nach unten ohne Ende. Jedes Ding hat eine eigene Größe, Maße in [daten.js](fenster-2/daten.js). Schwere Waffen und Scharfschützengewehr 6 x 2, Sturmgewehr und Schrotflinte 5 x 2, Maschinenpistole 4 x 2, Pistole 2 x 1, Brust 3 x 3, Vorräte 1 x 1. [Vorschlag]
- **Drehen** mit R, beim Ziehen oder beim Zeigen darauf. Beim Ziehen zeigt Grün, ob es passt, und gestreiftes Rot, wenn nicht. [Thread]
- **Fünf Boxen:** Weapon Case, Armour Trunk, Supply Tin, Keepsake Box, Scrap Bucket. Sie gehen mit Doppelklick als eigenes Fenster auf, brauchen weniger Platz als ihr Inhalt und haben auch keinen Boden. [Thread, Boxen: User]
- Boxen können neue Funde ihrer Art selbst einsammeln, je Box ein Schalter. An sind Rüstung, Vorräte und Extras, Waffen sieht man zuerst in der Tasche. [Vorschlag]
- "Tidy up" ordnet Tasche und Boxen. Niemand muss von Hand sortieren. [Thread]
- Suche, Gruppen und der Klick auf einen Platz zeigen Treffer aus Tasche und Boxen zusammen. Die eigene Ordnung bleibt dabei unberührt. [Thread]
- Was im Schrotteimer liegt, geht in den Schredder. Beseeltes nimmt er nicht an. [Thread, nach Game-Design]
- **Pistole:** Satz 2 zeigt die erste Pistole mit "Shared". Eine zweite legt man an, wenn Satz 2 in der Hand ist oder indem man sie dorthin zieht. [User, Bedienung: Thread]
- Das Zahnrad-ähnliche Abzeichen ist durch eine Raute ersetzt. [Thread]
- **Technik:** Das Raster ist in Unreal ein eigenes Widget, keine fertige Liste. Position, Drehung und Box jedes Dings muss der Server speichern. Die Entwurfslogik steht in [raster.js](fenster-2/raster.js).
- Mit Controller geht Anlegen, Öffnen und Aufräumen. Freies Verschieben und Drehen im Raster fehlt dort noch.

**Rückmeldung des Users am 2027-01-01:** [User]

- Gefällt deutlich besser, kann zum Großteil so bleiben.
- Beim Aufsteigen einer Waffe war keine Waffe zu sehen. Das muss sie.
- Jedes Teil soll man ansehen können, größer und als 3D-Objekt, das man frei dreht.
- Kleine Effekte lassen sich in passende Teile einbauen, zum Beispiel Nachtsicht in den Helm oder Federn gegen Sturzschaden in die Schuhe. Sie sind fest eingebaut und nicht mehr herauszunehmen. Die Geräte bleiben davon getrennt.

## Ansehen und Einbauen

Maßgeblich für Figur, Tasche und Ansehen: [vorschau.html](ansehen/vorschau.html). Bilder: [bilder](ansehen/bilder/).

- **Ansehen:** für jedes Ding, über "Inspect" oder F. Ziehen dreht, das Mausrad holt heran, Doppelklick stellt zurück. [User, Bedienung: Thread]
- **Aufstieg:** dasselbe Fenster, mit der Waffe in der Mitte, Funken und der Auswahl daneben. Der Fehler mit der fehlenden Waffe ist behoben. [Thread]
- **Einbauen:** in Helm, Brust, Handschuhe, Beine, Stiefel und Waffen. Ein Teil passt nur in eine Art von Ausrüstung. Über das leere Feld im Fenster oder indem man es auf die Ausrüstung zieht. [Vorschlag]
- **Fest für immer:** Vor dem Einbau sieht man das Teil schon am Modell, dann hält man den Knopf gedrückt. Ein kurzer Klick tut nichts. [User: endgültig, Halten: Thread]
- **Plätze:** einer von Anfang an, ein zweiter ab Selten, ein dritter ab Legendär. [Vorschlag]
- Eingebautes erkennt man in der Tasche an kleinen Messingpunkten. [Thread]
- Beispiele, alle Platzhalter: Night Lens, Ear Horn, Blast Plate, Cooling Vent, Quick Latch, Knee Piston, Bounce Springs, Felt Soles, Old Glass. [Vorschlag]
- Graue Teile mit Einbau nimmt der Schrotteimer nicht an. [Thread]

**Woher die 3D-Objekte kommen:** Sechs Waffen und Spares Startrüstung sind echte Modelle aus dem Branch `jam/modelle`, Stand d359b30, verkleinert mit [modelle-packen.py](ansehen/modelle-packen.py). Alles andere, auch die Einbauteile, ist aus seinem gemalten Bild gewölbt und hinten nur gespiegelt. Das ist ein Platzhalter.

**Folgen für andere Themen:**

- Game-Design: Regeln für Einbauteile. Night Lens und Nachtsichtgerät überschneiden sich, die Linse sollte deutlich schwächer sein. In berufe.md lassen sich Zieloptik, Großes Magazin und Kühlmantel schon als solche Teile lesen, Federstiefel wären dann ein Einbau.
- 3D: Ansatzpunkte für Einbauteile an jedem Rüstungsteil und jeder Waffe. Ein eigenes Modell je Einbauteil.
- 3D: Der Ring um Spares Rückenanzeige sieht wie ein Zahnrad aus. Abstand zu Warhammer prüfen.
- Technik: In Unreal zeigt das Fenster das Spielmodell über eine eigene kleine Szene. Nur laufen lassen, solange es offen ist.

**Rückmeldung des Users am 2027-01-01:** [User]

- Dass Einbauteile direkt am Modell zu sehen sind, gefällt sehr gut.
- Die Seele steigt nicht von selbst auf. Ein Knopf wertet sie auf, danach sieht man die Boni.
- Die Anzeige bis zur nächsten Stufe war viel zu groß.
- Jede Waffe braucht einen Platz für ein Visier, für das Zielen mit Rechtsklick: Eisenvisier, Rotpunkt, Zielfernrohre, etwa 10 bis 20 Arten. Ohne Visier kann man auch zielen, sieht aber nicht, wohin man trifft. Visiere verbessern die Zielgenauigkeit.
- Dazu größere Magazine und Trommelmagazine, Anhänger mit und ohne Werte und Siegel, die den Bedarf bis zum Aufstieg senken, zum Beispiel um 10 Prozent.
- In Richtung Tarkov, aber nur leicht.

## Waffen umbauen, Seele aufwerten, Zielen

In derselben Datei: [vorschau.html](ansehen/vorschau.html).

- **Seele aufwerten:** schmale Zeile unter der Waffe mit Stufe, Goldnaht, Zahl und dem Knopf "Raise soul". Er leuchtet erst, wenn genug Seele da ist, ein goldener Pfeil zeigt das auch in Tasche und Figur. Nach dem Klick wählt man einen von drei Boni. Das ersetzt den automatischen Aufstieg mitten im Kampf aus dem Game-Design. [User, Form: Thread]
- **Vier Plätze je Waffe:** Visier, Magazin, Anhänger, Siegel. Sofort offen, unabhängig von der Stufe. Die drei gestuften Plätze gelten nur noch für Rüstung. [Vorschlag]
- **Visier, Magazin und Anhänger sind abnehmbar,** Siegel und Einbauten in Rüstung bleiben für immer. Beim Abnehmen gehen sie in die Tasche. [Vorschlag, weil man Visiere sonst nie ausprobieren würde]

| Visier | Vergrößerung | Ruhe beim Zielen |
| --- | --- | --- |
| Field Irons, Ring Irons | keine | 4, 6 |
| Ember Dot, Tube Dot, Wide Window | keine | 8, 10, 9 |
| Stub Prism, Marksman Prism | 2x, 4x | 11, 14 |
| Owl Scope, sieht im Dunkeln | 3x | 12 |
| Old Glass, zeigt Schwachstellen | 5x | 15 |
| Patrol Scope, Long Scope, Moon Glass | 6x, 8x, 12x | 17, 20, 26 |

- Marksman Prism übernimmt die Rolle des vom User genannten ACOG. Der Name ist eine fremde Marke und kommt nicht ins Spiel. [Thread]
- Das Scharfschützengewehr kommt mit dem Long Scope, lässt sich aber auch ohne tragen. [Vorschlag]
- **Magazine:** Long (1,5-fach), Drum (2,5-fach, lädt langsamer), Taped Pair (lädt schneller), Big Belt Box nur für Patience, Shell Loop nur für die Schrotflinte. [Vorschlag]
- **Anhänger:** drei nur zum Schmuck, drei mit kleinem Wert. Sie schwingen beim Drehen mit. [Vorschlag]
- **Siegel:** 5, 10 oder 15 Prozent weniger Seele bis zur nächsten Stufe, eines je Waffe. Geprägtes Metall, ausdrücklich kein Wachs mit Papierstreifen. [Vorschlag]
- **Zielen:** Rechtsklick auf die Waffe im Fenster halten oder der Knopf "Aim". Jedes Visier hat ein eigenes Zielbild. Mehr Ruhe heißt weniger Schwanken, nicht zufällige Streuung. [Thread]
- Die Bilder der Waffen in Tasche und Figur zeigen immer den aktuellen Umbau. [Thread]
- Alle Namen und Werte sind Platzhalter.

**Folgen für andere Themen:**

- Game-Design: Das Spiel ist aus der Schulterperspektive. Beim Rechtsklick muss die Kamera dafür ans Visier wechseln. Das betrifft das Kerngefühl beim Schießen und muss dort entschieden und früh im Spiel getestet werden. Ohne Visier verschwindet beim Zielen auch das Fadenkreuz, aus der Hüfte bleibt es.
- 3D: [Ansatzpunkte](ansehen/modelle/info.json) je Waffe für Visier, Anhänger und Siegel, Visiere und Magazine als eigene Teile. Die festen Visiere der Waffenentwürfe 02 bis 06 habe ich für die Vorschau entfernt, bei Patience nur den oberen Aufsatz. Die Anbauteile in [anbau.js](ansehen/anbau.js) zeigen nur Platz, Größe und Bedienung. Sie sind keine Vorlage für das Aussehen, siehe unten.
- Spieldaten: Magazinwechsel ändert die Anzeige der Munition, auch Zahlen wie 75.

### Nur Testmodelle, nicht fürs Spiel

**Rückmeldung des Users am 2027-01-01:** Die Qualität der Zielfernrohre ist viel zu schlecht und darf so nicht veröffentlicht werden. Als vorübergehender Test ist sie in Ordnung. [User]

- **Gesperrt für Spiel, Trailer und Spielseite:** alle Visiere, Magazine, Anhänger und Siegel aus [anbau.js](ansehen/anbau.js), ihre kleinen Bilder in [teile](ansehen/teile/) und die aus Bildern gewölbten Gegenstände. [Thread, aus der Vorgabe des Users]
- **Bleibt gültig:** Plätze, Bedienung, Zielbilder als Idee und Ansatzpunkte. [Thread]
- **Was die echten Modelle brauchen:** [Vorschlag]
  - glaubwürdige Bauweise mit Schrauben, Klemmen, geriffelten Stellrädern, Fugen und abgerundeten Kanten
  - Oberflächen mit Kratzern, Abrieb an den Kanten, Staub und Fingerspuren
  - echtes Glas mit Tiefe, Beschichtung und Spiegelung
  - ein eigenes, genaueres Modell für den Blick hindurch, weil das Visier dann den halben Bildschirm füllt
- **Reihenfolge:** zuerst nur der Marksman Prism auf dem Sturmgewehr als Referenzstück. Geprüft wird in der Nahaufnahme und beim Zielen. Erst nach dem Ja des Users folgen die anderen. [Vorschlag, nach der Regel mit den Referenzecken]

**Abnehmbar** sind Visiere, Magazine und Anhänger. Der User hat die Übergabe mit dieser Festlegung freigegeben, sie ging am 2027-01-01 an Main. [User]

## Questbuch, Karte und Gebietsname

Maßgeblich: [vorschau.html](questbuch/vorschau.html). Bilder: [bilder](questbuch/bilder/). Gleiche schmale Fenster wie Figur und Tasche.

- **Questbuch (L):** links die Liste, rechts eine Quest mit Ortsbild, den Worten des Auftraggebers, den Schritten und der Belohnung. Höchstens drei kurze Sätze, wie in der Story festgelegt. [Vorschlag]
- **Verfolgen:** höchstens drei Quests. Ist die Anzeige voll, tauscht ein Klick die unterste Nebenquest aus, der Knopf nennt sie vorher. [Zahl: interface.md, Tausch: Thread]
- **Gleiche Nummer überall:** Questbuch, Anzeige, Minimap und Karte zeigen dieselbe Raute mit derselben Zahl. Hauptquest: volle Goldraute. Nebenquest: dunkle Raute mit hellem Rand. [Vorschlag]
- **Suchgebiet statt Punkt:** Muss man etwas suchen, zeigt die Karte einen Kreis. [Vorschlag]
- **Questanzeige:** Name, offene Schritte und Entfernung. Ein Klick öffnet die Quest. [Vorschlag]
- **Karte (M):** Zoom vom Planeten bis zur Minimap, Maße, Küsten und automatischer Ebenenwechsel sind aus der vom User freigegebenen [Spielerkarte](../karte/spielerkarte.html) übernommen. Neu sind Fenster, Questziele, Gebiete und die Liste rechts. Ein Klick auf die Minimap öffnet sie am Standort.
- **Ziel auf einer anderen Ebene:** Das Zeichen steht am nächsten Übergang, mit einer kleinen Treppe daneben. Die Entfernung gilt dann bis dorthin. [Regel: karte/clemency.md, Zeichen: Thread]
- **Unbekannte Gebiete:** nur gestrichelter Umriss und "Status: fine". Die Umrisse sind grob und folgen später dem Gelände. [Regel: welt.md]
- **Gebietsname:** drei Sekunden groß im oberen Drittel, im Kampf erst danach. Darunter klein, wie die Soldaten den Ort nennen, zum Beispiel "home". [Dauer und Regel: welt.md, zweite Zeile: Vorschlag]
- **Titel der Hauptquests:** "Impact" und "Lower Level" aus den Spieldaten auf jam/quests, dort Arbeitstitel und vom User nicht bestätigt.
- **H2b als ein Eintrag:** In den Spieldaten sind Geschütz, Uhr und Lautsprecher drei einzelne Quests. Im Questbuch stehen sie zusammen unter einem Titel, sonst belegen sie alle drei verfolgten Plätze. [Vorschlag]
- **Platzhalter:** der Titel "Somebody Lives Here", die Belohnungen von N2, N6, N16 und N17, die genauen Punkte der Nebenquests und die Auswahl der Ortsbilder. Die übrigen Questtexte stammen aus der Story.

**Folgen für andere Themen:** M fehlt noch in der Tastentabelle des Game-Designs, L trägt Main als Vorschlag ein. Die Spieldaten brauchen für H2b eine gemeinsame Gruppe mit Titel. Nebenquests brauchen Zielpunkte oder Suchkreise in den Spieldaten.

**Nicht geprüft:** Controller, Unreal.

**Freigabe am 2027-01-01:** Questbuch, Karte, Gebietsname und die Anzeige für Brille und Gerät sehen gut aus und können für den Moment so bleiben. [User]

### Ergänzung in "Linie": Brille und Gerät

Auftrag von Main am 2027-01-01. Entwurf: [Thread], vom User für den Moment freigegeben. Zuschaltbar in [vorschau.html](clean/vorschau.html) über "Vorschlag: Brille und Gerät". Ausgeschaltet bleibt die freigegebene Fassung unverändert. Bilder: [bereit und Pause](clean/bilder/linie-zusatz-dschungel.jpg), [Brille an](clean/bilder/linie-zusatz-nest.jpg), [Controller](clean/bilder/linie-zusatz-controller.jpg).

- **Platz:** links unter der Lebenslinie, als Gegenstück zu Q und X unter der Waffe. Taste N für die Brille, G für das Gerät.
- **Nur sichtbar, wenn etwas angelegt ist,** das man einschalten oder benutzen kann. Die Staubbrille wirkt von selbst und erscheint nicht.
- **Zustände:** bereit weiß. Eingeschaltet gold mit Strich darüber, wie beim nächsten Schritt der Kombo. In der Pause blass, mit Sekunden daneben.
- Das Symbol des Geräts wechselt mit dem angelegten Ding: Laterne, Puppe, Funkgerät. Gezeichnet ist bisher nur die Laterne.
- **Controller:** Steuerkreuz hoch für die Brille, runter für das Gerät. Links ist die Pistole, rechts die Tasche. Dafür rücken zwei Belegungen: "Show everything" auf hoch halten, Quests auf die Kartentaste halten. Rennen liegt auf L3, Hocken auf R3. Fähigkeit 9 rückt dafür von L3 und R3 auf LB und R3. Hinlegen hat am Controller keinen Platz, der User hat es noch nicht entschieden.
- **Tastenliste im [Einstellungsmenü](menue/vorschau.html)** an die Tabelle im Game-Design angeglichen: Shift rennt, Alt weicht aus, Strg hockt, Z legt hin, dazu F, N und G. "Show everything" lag auf Alt und rückt auf Tab. V fehlt absichtlich, weil die Taste nur zum Testen dient.
- Geprüft in 384 Zuständen, keine neue Überschneidung. "Leiste" hat die Ergänzung noch nicht.

**Questbuch-Taste:** L, wie in World of Warcraft. In der Tastentabelle ist L frei. Main hatte J als Beispiel genannt.

## Gespräch, Tod und Ende

Maßgeblich: [vorschau.html](szenen-ende/vorschau.html). Bilder: [bilder](szenen-ende/bilder/). Nichts davon hält die Welt an, alles gilt je Spieler.

**Gespräch** [Vorschlag]

- Schmaler Streifen unten, über den Fähigkeiten. Gesicht und Umgebung bleiben frei.
- Höchstens drei kurze Sätze, sofort lesbar, ohne Schreibmaschineneffekt. Darunter Aufgabe und Belohnung. [Satzlänge: Story]
- Die Antworten beschreiben, was man tut, denn der Spieler spricht nie: Quest annehmen, nachfragen, jetzt nicht. [Regel: Story]
- Mausrad, Pfeiltasten oder Steuerkreuz wählen, E bestätigt. So bleibt die Maus zum Umsehen frei. Esc oder Weggehen beendet das Gespräch, ein Treffer ebenfalls.
- Raute über dem Kopf: dunkel heißt neue Quest, blass läuft noch, hell heißt abgeben. Hauptquests in Gold.
- Die vertonten Sätze der Hauptgeschichte laufen als Untertitel ohne Streifen.

**Tod** [Vorschlag]. Im Game-Design war dazu nichts festgelegt. Der Code auf jam/spiel setzt nach 2,5 Sekunden in die Mitte zurück.

- "You are down. Your rifle is fine." Name des Gegners, sein Angriff und ein Satz, was dagegen hilft, dazu die zwei Treffer davor.
- Ist ein Begleiter oder Mitspieler in der Nähe, hilft er in etwa 6 Sekunden auf. Man kann auch sofort am nächsten sicheren Punkt aufstehen. Allein gibt es nur das zweite.
- Man verliert nichts: keine Seele, keine Beute, keinen Questfortschritt. Es kostet nur den Rückweg.
- Im Nest ist der sichere Punkt die Schleuse. Die Brutmutter beginnt neu, wenn alle am Boden liegen.
- Kein Blut, keine Verletzung. [Regel: waffen.md]

**Ende**

- Auf dem Dach laufen die Zeilen H9-07 bis H9-14, die Kampfanzeige ist ausgeblendet. Nach "Four hundred and eleven" gehen die drei Fernziele nacheinander an: Forbearance, Deep Kindness, Safe Arrival. Danach "Spare. Pick one." [Ablauf: Story und Welt]
- Danach fällt der Titel mit den schwingenden Marken ins Bild. "Posts gone quiet" zählt von 412 auf 411. [Vorschlag]
- Keep playing, Credits, Main menu. Weiterspielen führt zurück aufs selbe Dach. [Weiterspielen: Story und Jam]
- Esc springt zum Titel. Dauer der Zeilen bis zum Titel rund 26 Sekunden.
- "Main menu" ist im Entwurf ohne Funktion.

**Folgen für andere Themen:** Game-Design: Regeln zum Tod festlegen. Technik: letzte Treffer mit Gegner und Angriff merken, sichere Punkte je Gebiet, Aufhelfen. Welt: drei einzeln schaltbare Fernlichter. Jeder Angriff braucht einen kurzen Satz, was dagegen hilft.

**Nicht geprüft:** echter Controller, Unreal, Zusammenspiel mit mehreren Spielern.

**Rückmeldung des Users am 2027-01-01:** [User]

- **Tod:** Es braucht eine richtige Mechanik. Man fällt und bleibt liegen. Vom letzten Gebiet aus fliegt man mit einer Drohne zurück, ähnlich dem Geisterlauf in World of Warcraft. Sie hat ein Wiederbelebungs-Serum dabei. In der Gruppe kann einen jemand aufheben. Ersatz aus Kryokapseln hat er selbst wieder verworfen.
- **Gespräch:** Es braucht Auto wie in Silver Palace, damit die Hauptgeschichte von selbst weiterläuft. Die Antworten sollen nicht unten kleben, sondern so liegen, wie es heute üblich ist.
- Zum Ende hat er sich nicht geäußert.

Gespräch und Tod in `szenen-ende/` sind damit überholt. Von dort gilt nur noch das **Ende**.

## Gespräch und Tod, zweite Fassung

Maßgeblich: [vorschau.html](gespraech-drohne/vorschau.html). Bilder: [bilder](gespraech-drohne/bilder/).

**Vorbild:** [Spielbild aus Silver Palace](https://image.thenerdstash.com/2026/12/28200313/Silver-Palace-Red-Rose.jpg) in einer [Besprechung](https://thenerdstash.com/silver-palace-review-an-enthralling-detective-experience/), nur zum Ansehen. Übernommen ist der Aufbau: Kamera nah am Gesicht, kein Kasten, Name farbig vor dem Text, Antworten rechts auf halber Höhe mit der Taste davor, Verlauf oben links, Auto und Skip oben rechts. Symbole, Schriften, Farben und Bilder sind eigene. Spieler klagen dort, dass [Zeilen zu früh weiterspringen](https://dragonchasers.com/2026/12/16/silver-palace-weighed-measured-and-found-wanting/).

**Gespräch** [User: Auto und Lage der Antworten. Rest: Vorschlag]

- Die Kamera wechselt zum Sprecher, die Kampfanzeige ist aus.
- **Auto (Q)** ist an und bleibt gemerkt. Der Ring um das Zeichen zeigt, wann die nächste Zeile kommt. Im Spiel wartet Auto immer, bis die Stimme fertig ist, danach 0,5 Sekunden.
- Bei Antworten hält Auto an. Ohne Auto geht es mit E, Leertaste oder Klick weiter.
- **Skip (X)** springt bis zur nächsten Antwort oder ans Ende und fasst danach in einem Satz zusammen. Alles Übersprungene steht im Log.
- **Log (L)** zeigt alle Zeilen und die eigenen Antworten. Solange es offen ist, wartet das Gespräch.
- Antworten: Mausrad, Pfeile, 1 bis 3 oder Maus, E bestätigt. Das Zeichen davor sagt, was passiert: Haken nimmt an, Sprechblase fragt nach, Tür beendet, Figur ist eine Geste.
- Spare spricht weiterhin nie. In der Hauptgeschichte antwortet er mit Gesten. "Nod" und "Shake your head" bei H2-14 sind eine Ergänzung von mir und ändern den Verlauf nicht.
- Rufe im Kampf und Funksprüche bleiben Untertitel ohne Kamerafahrt.

**Tod** [User: Ablauf. Einzelheiten: Vorschlag]

1. Man fällt und bleibt liegen: was einen erwischt hat und was dagegen hilft.
2. **Rettungsdrohne:** startet am letzten sicheren Punkt. Man fliegt sie selbst, W fliegt, Maus oder A und D lenken, Shift schneller. Q schaltet den Autopiloten ein. Gegner beachten sie nicht. Eine goldene Lichtsäule und die Entfernung zeigen den Körper.
3. **Serum:** E halten. Man steht dort auf, wo man lag, mit halbem Leben und 3 Sekunden Schutz.
- **In der Gruppe:** Begleiter oder Mitspieler helfen auf, ohne Serum. Die Drohne bleibt als zweiter Weg.
- Man verliert nichts. Der Preis ist der Flug, je weiter weg man stirbt, desto länger.
- **Bosskampf:** Die Drohne wartet am Eingang, bis der Kampf vorbei ist. Dort hilft nur die Gruppe. Liegen alle, beginnt der Boss neu. Allein ebenso.
- Liegt der Körper an einer unerreichbaren oder überrannten Stelle, darf die Drohne bis zu 10 m daneben landen.

**Einheitlich:** Auswahl steht in Gespräch und Tod rechts, die Taste links davor.

**Controller:** Gespräch: A weiter und bestätigen, Y Auto, X Skip, View Log, B beenden. Drohne: RT fliegen, linker Stick lenken, Y Autopilot, A halten für das Serum.

**Folgen für andere Themen**

- **Story:** Die Regel "Dialoge halten niemanden fest" gilt für Hauptszenen an sicheren Orten nicht mehr. Wer im Gespräch ist, kann nicht getroffen werden, die Welt läuft weiter. In der Gruppe sieht jeder die Szene für sich.
- **3D und Animation:** Gesichter in Nahaufnahme für Garrity, Ovid, Hobday und Lowe, mit Mimik und Lippenbewegung. Das ist viel Arbeit und die höchste Qualitätsstufe im Spiel. Rückfall: Oberkörper statt Gesicht.
- **3D:** ein Modell der Rettungsdrohne mit Serum und Greifarm.
- **Technik:** sichere Punkte je Gebiet, Körper bleibt liegen, Drohne als steuerbare Figur je Spieler, letzte Treffer merken.
- **Game-Design:** diese Todesregeln übernehmen.

**Nicht geprüft:** echter Controller, echte Stimmen, Unreal.

**Freigabe am 2027-01-01:** Gespräch und Tod mit Drohne dürfen so an Main. [User]

## Ende mit Abspann, zweite Fassung

Maßgeblich: [vorschau.html](abspann/vorschau.html). Bilder: [bilder](abspann/bilder/). Das Ende in `szenen-ende/` ist damit überholt.

**Wunsch des Users am 2027-01-01:** Nach dem Boss ein Abspann und ein klarer Hinweis, dass die Demo vorbei ist. Er war sich dabei selbst nicht sicher. [User]

1. Boss tot, Aufzug, kurzer Weg aufs Dach. Dort laufen die Zeilen H9-07 bis H9-14, die Fernlichter gehen an. [Story]
2. Titel, "Posts gone quiet" von 412 auf 411, darunter **"End of chapter one"**. [Vorschlag]
3. **Abspann:** links Bilder von der Ankunft bis zum vollen Posten, rechts rollt die Liste. Leertaste halten beschleunigt, Esc überspringt. [Vorschlag]
4. "Thank you for playing.", dann Keep playing, Credits, Main menu. [Vorschlag]

- **Das Wort "Demo" steht absichtlich nicht im Spiel.** Auf itch.io sind als Demo markierte Uploads nicht zugelassen, und ein Ausschnitt eines Spiels als Demo ebenfalls nicht ([Regeländerungen](../../docs/rule-changes-2027-01-01.md), [Regeln](../../docs/rules.md)). Ob das Wort im Spiel selbst schaden würde, steht dort nicht. "Chapter one" sagt dasselbe ohne das Risiko. [Thread]
- Der Abspann nennt die Ausrüstung vor den Leuten, wie es der Cult tun würde. Calder steht zweimal darin, weil es zwei waren. [Vorschlag]
- Dauer ohne Überspringen: Dach 23, Titel 7, Abspann 42 Sekunden. Der Kameraschwenk im Spiel kommt dazu.
- Bei reduzierter Bewegung rollt nichts von selbst, die Liste lässt sich selbst schieben.
- "[Team name]" ist ein Platzhalter. Es gehören nur Namen hinein, die das Team öffentlich zeigen will.
- Die Liste ist ein Entwurf. Vor der Abgabe mit `ki-und-assets-protokoll.md` abgleichen: nur nennen, was wirklich im Spiel ist, Musik und Stimmen ergänzen, Pflichthinweise prüfen, auch den von Unreal.

**Nicht geprüft:** echter Controller, Unreal. "Main menu" ist im Entwurf ohne Funktion.

**Rückmeldung des Users am 2027-01-01:** [User]

- Abspann und Schluss gefallen. Die Dachszene davor muss überarbeitet werden, weil sie nicht das echte Spiel zeigt. Seine Idee: die reale Spielwelt benutzen.

**Daraus:**

- **Im Spiel ist das Ende keine Bild- oder Videoeinlage.** Die Dachszene läuft live in Unreal, mit der eigenen Figur, der angelegten Rüstung und Waffe und den anderen Figuren. Auch Titel und letzter Bildschirm liegen über der laufenden Welt. [Thread, aus der Idee des Users]
- **Kamera:** beginnt über der Schulter, fährt zur Brüstung und schwenkt nach "Four hundred and eleven" zu Stadt, Mine und Anflugringen. Beim Titel bleibt sie stehen. [Vorschlag]
- **Abspann:** Aufnahmen aus dem fertigen Spiel an sechs festen Stellen: Ankunft, Nordtor, Ruine, Halle des Porters, Nest, fertiger Posten. Sie entstehen vorab in Unreal, damit nichts geladen werden muss. [Vorschlag]
- **Der Entwurf zeigt jetzt die echten 3D-Modelle:** Prüfbilder aus Blender, jam/welt 6042985 und jam/pflanzen 59ee1a3. Aus Unreal gibt es noch keine Aufnahmen.
- **Fehlt im 3D-Modell:** Nachthimmel, Stadt mit dem einen Licht, Mine, Anflugringe, Figuren auf dem Dach. Die Story verlangt Nacht, das Prüfbild zeigt Abend.

Ovid, Hobday und Lowe sind im Gespräch an die Figurenentwürfe angeglichen (`ovid-04.webp`, `npc-02.webp`).

**Freigabe am 2027-01-01:** Das Ende mit der echten Spielwelt darf so an Main. [User]

**Offen:** Welcher Name steht unter "Created by"?
