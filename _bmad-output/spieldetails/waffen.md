# Waffen

Stand 2027-01-01. Kennzeichnung wie im [Game-Design](game-design.md). Namen sind Arbeitsnamen.

## Vorgaben des Users

- Grundsätzlich an Tabula Rasa orientieren.
- Auf jeden Fall dabei: Scharfschützengewehr, Maschinenpistole, Sturmgewehr, schweres Maschinengewehr, Schrotflinte und mehrere Pistolen.
- Die Maschinenpistole gehört zu einer Schurkenklasse, die viel herumläuft, von hinten angreift und vielleicht betäubt.
- Die Schrotflinte ist der Klassiker gegen Käfer.
- Eigene Waffen, nur angelehnt an heutige, keine echten Modelle oder Namen.

## Was Tabula Rasa hatte

Das [Fan-Wiki](https://tabularasa.fandom.com/wiki/Weapon) nennt 14 Waffenarten. Als Suchauszug sichtbar waren: Gewehr, Schrotflinte, Maschinengewehr, Leech Gun (saugt Leben ab), Raketenwerfer, RPG, Polarity Gun (Strahl), Injector, Propellant Gun (Flammenwerfer), Stab und Klinge. Pistole und Netzwerfer gab es [ebenfalls](https://giantbomb.com/wiki/Games/Richard_Garriotts_Tabula_Rasa). Dazu acht [Schadensarten](https://tabularasa.fandom.com/wiki/Damage_type).

## Waffen im Jam

Auswahl: [User]. Verhalten und Klassen: [Vorschlag].

| Waffe | Klasse | Gefühl | Stärke | Schwäche |
| --- | --- | --- | --- | --- |
| **Sturmgewehr** | Light Assault | Ruhig, verlässlich, trifft im Laufen | Alles ein bisschen | Nichts überragend |
| **Maschinenpistole** | Schurke | Schnell, leicht, rattert | Von hinten und aus nächster Nähe, schnellstes Laufen | Kurze Reichweite, schwach gegen Panzer |
| **Scharfschützengewehr** | Scharfschütze | Ein Schlag, langer Hall | Schwachstellen, große Entfernung, Zoom | Langsam, hilflos im Gedränge |
| **Schrotflinte** | Light Assault, mit Schild Tank | Wuchtig, wirft Kleine um | Gruppen direkt vor einem | Ab mittlerer Entfernung kaum Wirkung |
| **Schweres Maschinengewehr** | Heavy Assault | Brummt, baut sich auf, schiebt einen zurück | Ganze Reihen, zerlegt Gefallene | Langsam, läuft erst an |

### Pistolen in der Nebenhand

Alle mit unendlicher Munition. Auch sie haben Seele und Werte.

| Pistole | Besonderheit |
| --- | --- |
| **Dienstpistole** | Ausgewogen, hat jeder von Anfang an |
| **Schwere Pistole** | Sechs harte Schüsse, gut auf Schwachstellen |
| **Betäubungspistole** | Wenig Schaden, der dritte Treffer betäubt kleine Gegner kurz. Passt zur Schurkenklasse |

### Startwahl

Scharfschützengewehr, Sturmgewehr oder Maschinenpistole. Die Schrotflinte findet man in der unteren Ebene, das schwere Maschinengewehr Patience kommt in der großen Welle. Ab der Welle hat man beide Waffensätze.

### Schurke

- Hauptangriff von hinten: deutlich mehr Schaden. In einer Gruppe greifen Gegner andere an, allein hilft die Betäubung, um hinter sie zu kommen.
- Kombo: 1 Blendladung betäubt, 2 Sprung hinter das Ziel, 3 Salve in den Rücken.
- Waffenfähigkeit: lädt sich durch Ausweichen im letzten Moment und Treffer von hinten auf.
- Die Klasse kommt nach Light und Heavy Assault. Die Waffe selbst ist schon vorher spielbar.

## Startwerte

[Thread] Zum ersten Testen, nicht zum Festhalten. Gerechnet gegen einen Läufer mit 100 Leben, ohne Schwachstelle und ohne Nachladen.

| Waffe | Schaden je Schuss | Schuss je Minute | Magazin | Treffer bis tot | Zeit bis tot | Schaden je Sekunde |
| --- | --- | --- | --- | --- | --- | --- |
| Sturmgewehr | 25 | 600 | 30 | 4 | 0,3 s | 250 |
| Maschinenpistole | 16 | 900 | 40 | 7 | 0,4 s | 240 |
| Scharfschützengewehr | 250 | 50 | 5 | 1 | 0,0 s | 208 |
| Schrotflinte (8 Kugeln zu 18) | 144 | 70 | 8 | 1 | 0,0 s | 168 |
| Schweres Maschinengewehr, Patience | 34 | 520 | 75 | 3 | 0,2 s | 295 |
| Dienstpistole | 30 | 300 | 12 | 4 | 0,6 s | 150 |

- Im Spiel gelten die Werte aus `weapons.json`. Patience ist am 2. Januar 2027 angeglichen, 600 Schuss Reserve. [Main] Auch die Schrotflinte weicht ab: 6 Schuss, 95 je Minute.
- Schwachstelle: doppelter Schaden, beim Scharfschützengewehr dreifach.
- Von hinten: 50 Prozent mehr mit der Maschinenpistole.
- Das schwere Maschinengewehr braucht etwa eine halbe Sekunde zum Anlaufen. Geschosse gehen durch kleine Gegner hindurch.

## Wie Treffer aussehen

- Wuchtig, aber ohne menschliches Blut. Am liebsten wäre dem User mehr Blut und Innereien, wegen der Jam-Regeln gilt für den Beitrag die mildere Fassung. [User]

Umsetzung: [Thread]

- Bei Kreaturen kracht es richtig: Panzer splittern, Beine und Platten fliegen ab, sie platzen auf. Flüssigkeit und Inneres in Bernstein, Grün oder Violett, nie rot.
- Auch das kluge Volk verliert Rüstung und sackt zusammen, wird aber nicht zerrissen. Es sieht menschenähnlicher aus.
- Bei Menschen sieht man nie Verletzungen. Das passt zur Vorgabe, dass Brutalität dort angedeutet bleibt.
- Einstellung "Effekte bei Treffern": voll oder reduziert. Reduziert ohne Flüssigkeit und abgetrennte Teile.
- Im Trailer keine langen Nahaufnahmen vom Zerlegen.
- Eine härtere Fassung ist nach dem Jam möglich. Dafür bleiben Farbe und Menge der Flüssigkeit einstellbar angelegt.

### Was die Regeln sagen

Geprüft am 2027-01-01.

| Quelle | Befund |
| --- | --- |
| [Jam-Seite](https://joinaigamejam.com/) | Kein ausdrückliches Verbot von Blut gefunden. Verlangt wird nur "suitable for livestreaming", ohne nähere Erklärung |
| Entwurf der Teilnahmebedingungen, siehe [Regeländerungen](../../docs/rule-changes-2027-01-01.md) | Inhalte, die gegen Regeln der Streamingplattformen verstoßen, können abgelehnt werden |
| [Twitch](https://safety.twitch.tv/s/article/Content-Classification-Guidelines?language=en_US), nur als Suchauszug | Blutige Spiele sind erlaubt, brauchen aber einen Warnhinweis. Gewalt nur um der Gewalt willen ist verboten |
| [YouTube](https://support.google.com/youtube/thread/383711785/youtube-s-strengthened-approach-to-online-gambling-and-graphic-violence-in-gaming?hl=en), nur als Suchauszug | Blutige Videos können eine Altersgrenze bekommen. Wer nicht angemeldet ist, sieht sie dann nicht |

Der letzte Punkt wiegt am schwersten: Abgestimmt wird nur über den Trailer. Eine Altersgrenze könnte Stimmen kosten.

## Woran eine Waffe fertig ist

[Thread] Das Schießen ist die oberste Priorität. Eine Waffe gilt erst als fertig, wenn alles davon stimmt:

1. Der Schuss kommt ohne spürbare Verzögerung.
2. Eigener Klang für Schuss, Hall, Nachladen und leeres Magazin. Die schwere Waffe spürt man im Bass.
3. Rückstoß, den man lernen kann, statt Zufall.
4. Gegner reagieren sofort: zucken, taumeln, fallen in Schussrichtung.
5. Ein Treffer, ein Schwachstellentreffer und ein Abschuss klingen und sehen unterschiedlich aus.
6. Nachladen hat einen Rhythmus und lässt sich durch Ausweichen abbrechen.
7. Der User hat sie gespielt und für gut befunden.

## Baureihenfolge

[Thread]

1. Sturmgewehr und Dienstpistole, bis das Schießen überzeugt
2. Schweres Maschinengewehr
3. Maschinenpistole und Scharfschützengewehr, damit die Wahl am Anfang vollständig ist
4. Schrotflinte
5. Die beiden anderen Pistolen

1 bis 3 gehören zum [Kern](game-design.md#kern-zuerst-bauen).

## Für später

Nach dem Vorbild von Tabula Rasa: Flammenwerfer, Granatwerfer, Raketenwerfer, Netzwerfer, eine Waffe, die Leben absaugt, eine Strahlenwaffe und Klingen. Dazu Schadensarten wie Feuer, Strom und Säure. Im Jam gibt es nur normalen Schaden und die Zustände aus den [Kombos](game-design.md#kombos).
