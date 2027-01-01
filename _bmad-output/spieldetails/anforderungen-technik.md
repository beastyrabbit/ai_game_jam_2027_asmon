# Anforderungen an die Technik

Stand 2027-01-01. Was das Design von der Technik braucht. Engine, Mehrspieler und Hosting entscheidet der Technik-Thread.

## Fest

- Mindestens 60 Bilder pro Sekunde, nach oben offen bis etwa 300. [User]
- Direkte, nicht schwammige Steuerung. [User]
- Einstellungen mindestens für Unschärfe und V-Sync. [User]
- Allein vollständig durchspielbar. [User]
- Andere Spieler sind sichtbar und können mitkämpfen. [User]
- Keine zerstörbare Umgebung. [User]
- Gegner reagieren sichtbar auf Treffer. Auch am Boden liegende Gegner reagieren weiter auf Beschuss. [User]
- Hauptgeschichte vertont. [User]
- Echtes MMO mit Server und Client, mehr als 40 Spieler auf einer Karte. [User, im Technik-Thread]
- Dungeons für genau 6 Spieler. Allein mit fünf vom Spiel gesteuerten Begleitern. [User]
- Mehrere Schwierigkeitsgrade für denselben Dungeon. [User]
- Später ein Raid bis 40 Spieler mit dynamischer Anpassung. [User]
- Open World mit großer, zusammenhängender Karte. Keine Einzelkarten. [User]
- Ohne eigenes Konto, ohne zusätzliche Installation und ohne besondere Geräte spielbar. [Jam-Regeln]

## Aus dem Design abgeleitet

- Drei Startwaffen mit eigenem Verhalten, im Outpost wechselbar.
- Loot mit sechs Seltenheitsstufen und zufälligen Zusatzwerten, pro Spieler. Ausrüstung wird dauerhaft auf dem Server gespeichert.
- Jede einzelne Waffe speichert ihre Abschüsse dauerhaft. Der Server zählt sie.
- Zwei Waffensätze mit je Haupthand und Nebenhand, schneller Wechsel ohne spürbare Verzögerung. Andere Spieler sehen, welche Waffe man hält.
- Haupthand mit Magazin und begrenztem Vorrat, Pistole mit unendlicher Munition, Werte pro Waffe.
- Zoom für das Scharfschützengewehr. Gegner müssen auch auf größere Entfernung sichtbar sein und reagieren.
- Angriffe der Gegner können Bereiche am Boden gefährlich machen. Die Warnung muss rechtzeitig und für alle gleich sichtbar sein.
- Viele Gegner gleichzeitig für die schwere Waffe. Die Anzahl steht noch nicht fest.
- Ziel rund 100 Gegner: 20 Grundkörper mit je 5 Formen, dazu ein Boss. Neue Formen müssen sich über Größe, Zusatzteile, Werte und Wirkungen anlegen lassen, ohne jedes Mal neu zu programmieren.
- Keine Ladepausen zwischen den Gebieten, möglichst auch nicht beim Gang ins Nest.
- Demo-Region etwa 1,5 mal 1,5 Kilometer, Grenzen durch Fluss, Steilwand und zerstörte Brücke. Karte und Gebiete in welt.md.
- Weitere Regionen müssen sich später nahtlos anschließen lassen.
- Weite Sicht bis zum Horizont bei mindestens 60 Bildern pro Sekunde.
- Mehrere Gebiete mit eigener Gegnerauswahl: Ruine, Straße im Urwald, Sumpf, Lager, Nest.
- Der Platz im ZIP ist begrenzt: 512 MiB gepackt, 2 GiB entpackt.
- Ein sehr großer Boss mit drei Phasen und zwölf Angriffsmustern, dazu vier Minibosse. Leben und Zahl der Eier hängen am Modus.
- KI-Begleiter finden ihren Weg durch den ganzen Dungeon, erkennen Bodenangriffe und weichen aus.
- Ausweichen und Bodenangriffe müssen auch bei Verzögerung im Netz fair wirken: Was auf dem eigenen Bildschirm ausgewichen ist, darf nicht treffen.
- Kreaturen verlieren bei Treffern Platten und Gliedmaßen. Farbe und Menge der Flüssigkeit sind einstellbar, dazu gibt es eine reduzierte Fassung ohne Flüssigkeit und abgetrennte Teile.
- Gefallene Gegner bleiben eine Zeit lang liegen und können wieder aufstehen, solange sie nicht zerlegt sind.
- Kluge Gegner nutzen Deckung und wechseln die Stellung.
- Große Angriffswelle mit eigenen Leuten an der Seite, danach ein Dungeon mit Boss. Wer beim Alarm am selben Punkt der Geschichte steht, kommt gemeinsam in eine Phase.
- Bestenlisten für Schießstand und endlose Wellen, zuerst nur lokal gespeichert, ohne Server und Konto.
- Reparierbare Gegenstände mit zwei Zuständen, die in der Welle wirken: Geschütz, Uhr, Lautsprecher.
- Sprechzeilen laufen während des Spielens, überspringbar, im Nest wahlweise von Begleitern oder über Funk.
- Phasing am Outpost, voraussichtlich drei Phasen. Die Phase des Gruppenleiters gilt für die Gruppe. Kein Wechsel im Kampf. [Phasing und Gruppenleiter: User]
- Innerhalb einer Phase sieht jeder Spieler seinen eigenen optischen Ausbaustand.
- Belohnungen und Questfortschritt werden pro Spieler gerechnet, auch wenn mehrere denselben Gegner bekämpfen.
- Ein großer Skilltree mit mehreren gespeicherten Verteilungen je Spieler. Beim Waffenwechsel wechselt die Verteilung sofort mit.
- Abbaubare Brocken, Pflanzen und Grabungsstellen mit eigenem Zustand je Spieler.
- Werkbank mit Rezepten, aufstellbare Geräte wie Puppe und Geschütz. Gegner können von einer Puppe abgelenkt werden.
- Interface mit frei verschiebbaren Elementen und gespeicherten Anordnungen. Liste der Elemente und Einstellungen in interface.md.
- Fähigkeitenleiste mit 9 Plätzen je Waffensatz, alle Tasten frei belegbar.
- Zustände an Gegnern, zum Beispiel geölt, betäubt oder markiert. Jeder Spieler sieht sie und kann sie auslösen.
- Quests mit mehreren Auftraggebern, Ketten, Funkaufträgen und Folgen, die pro Spieler gespeichert werden.
- Ein Truck fährt eine Strecke ab und kann begleitet und verteidigt werden.
- Controller mit frei belegbaren Tasten, automatische Umschaltung der Anzeigen. Keine Pause. Interface nach `_bmad-output/interface/entscheidungen.md`.
- Text in 17 Sprachen: alle Texte getrennt vom Code, nur benutzte Zeichen der asiatischen Schriften einbetten, Ersatzschrift für Namen und Chat.
- Leuchtende Flächen an Rückenplatte und Waffen, deren Füllung Leben und Munition zeigt.
- Figur aus Grundkörper und einzeln wechselbaren Rüstungsteilen, 36 Rüstungen mit 180 Teilen, frei mischbar, für alle Mitspieler sichtbar. Siehe ruestungen.md.
- NPC-Soldaten auf Patrouille mit echtem Kampf und Tod, höchstens 15 je Kartenkopie, auf Grundlage der KI-Begleiter. Dazu feste Arbeitsszenen mit bleibendem Ergebnis. Siehe lebendige-welt.md.
- Das Nest läuft für jede Gruppe getrennt, der Übergang soll nahtlos wirken.
- Das Spiel muss ohne andere Spieler funktionieren, auch bei der Prüfung durch die Organisatoren.

## Vorläufige Leitplanken aus der Technik

Vom User noch nicht bestätigt, ebenso wie die Engine. Gemessen ist noch nichts. Einzelheiten auf Branch `jam/technik` in `_bmad-output/technik/empfehlung.md`.

| Leitplanke | Umsetzung im Design |
| --- | --- |
| Bodenangriffe nur als Kreis, Kegel, Linie, Ring, Warnung ab einer Sekunde | Alle Angriffe der Brutmutter passen. Einziger Sonderfall ist der Sog, mit einfachem Ersatz |
| Ein Bildersatz je Gegnerfamilie | Übernommen |
| Phasen ohne neue Hindernisse | Übernommen, war so geplant |
| Obergrenze für Gruppen im Nest, weitere auf eigenem Server | Schleuse verdeckt die Ladezeit |
| Baukasten für die Welt | Gebiete unterscheiden sich durch Aufbau, Licht und Nebel |

## Hängt an offenen Designfragen

- Derzeit keine.
