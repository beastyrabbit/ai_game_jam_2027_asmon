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
