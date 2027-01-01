# Kampfbildschirm: drei Richtungen

Stand 2027-01-01. Grundlage: [Anforderungen](../../spieldetails/interface.md) und [Entscheidungen](../entscheidungen.md). Alle drei Richtungen haben denselben Aufbau und denselben Inhalt. Sie unterscheiden sich nur in Material, Schrift, Form und darin, wie ein Wert gezeigt wird.

Ansehen: [vorschau.html](vorschau.html) öffnen und oben Richtung und Szene wählen. Fertige Bilder in 1920 x 1080 liegen in [bilder/](bilder/).

Die Entwürfe hat Claude (Fable 5.2) in Claude Code gebaut. Es wurden keine Bilder erzeugt. Die beiden Spielbilder im Hintergrund stammen aus `../szenen/`.

## Was in allen drei gleich ist

- Jeder Block trägt `data-el` mit einem festen Namen und lässt sich einzeln verschieben, skalieren und ausblenden.
- Trupp, Chat und Erfahrung sind als "später" markiert (`data-phase="later"`). Der Haken in der Vorschau blendet sie aus.
- Das Questziel hat überall dieselbe Form: eine Nadel in der Welt, auf der Karte und in der Questanzeige.
- Formen statt nur Farben:
  - Gute Zustände zeigen mit der Spitze nach oben, schlechte nach unten.
  - Karte: Verbündete sind Kreise, Gegner Dreiecke, besondere Gegner größere Dreiecke, man selbst ein Pfeil.
  - Seelenstufe: Ring (seelenlos), Dreieck, Raute, Fünfeck, Sechseck, Stern. Dazu immer der Name der Stufe.
  - Alter eines Gegners: ein, zwei oder drei Ringe vor dem Namen.
  - Ansage des Bosses: Das Zeichen vor dem Namen zeigt die Form am Boden (Linie, Kegel, Ring, Kreis).
- Kombo 1-2-3: Die drei Plätze hängen sichtbar zusammen. Der nächste Schritt steht höher, trägt das Wort "Next" und pulsiert. Ein erledigter Schritt ist abgehakt oder abgeknipst.
- Die Goldnaht kommt je Richtung genau einmal vor: als Fortschritt der Seele unter dem Waffennamen. Sie wächst mit der Seele.
- In der Nest-Szene ist Patience aktiv, deshalb zeigt die Leiste dort die schwere Klasse (Stomper, Oil can, Fire roller, Shockwave). So sieht man auch den Wechsel der Leiste.

## A: Service Plate

**Idee:** Jeder Block ist eine kleine Platte aus geschwärztem, abgegriffenem Stahl mit gekappten Ecken, wie eine Erkennungsmarke. Werte sind Keramikplättchen in einer Fassung, Ladungen sind Messingnieten, die Kombo hängt an einer Kugelkette.

**Farben:** Stahl `#191817`, Rand `#5c5955`, Keramik `#ece2c8`, gedämpfte Schrift `#b9ae93`, Oxidrot `#b3412b`, Gefahr `#e8683f`, Messing `#d1a84e`, Ansage `#f2a541`.

**Schrift:** Martian Mono, schmal gestellt. Beschriftung in Großbuchstaben wie eingeschlagen, Sätze in normaler Schreibweise.

**Goldnaht:** Ein Riss im Stahl unter dem Waffennamen, so weit mit Gold gefüllt wie die Seele reicht.

**Stärken**
- Am nächsten an der Erkennungsmarke und an der Rüstung aus dem Titelbild.
- In beiden Szenen gleich gut lesbar, weil jede Schrift auf ihrer eigenen dunklen Platte steht.
- Plättchen und Nieten lassen sich zählen. Das passt zu Ladungen und Magazin.
- Messing steht fast nur dort, wo man etwas tun soll.

**Schwächen**
- Am schwersten. Es liegt am meisten Fläche über dem Bild.
- Die Schrift mit fester Breite braucht Platz: Lange Questtitel brechen um, der Chat fasst nur kurze Zeilen.
- Viele kleine Platten können bei vollem Bildschirm unruhig wirken.
- Die Platte mit Rand und Rauschen ist in Unreal eine eigene Textur. Das ist wenig, aber mehr als in B.
- Feste Breite und Großbuchstaben können kühl und technisch wirken.

## B: Standing Orders

**Idee:** Das Interface ist eine Drucksache des Kults: schwarz gedruckte Felder, Linien, Kästchen zum Ankreuzen, Abschnitte mit Lochkante. Alles ist flach, ohne Verlauf und ohne Schatten. Helles Papier erscheint nur dort, wo man handeln soll.

**Farben:** Druckschwarz `#141310`, Papier `#efe5cb`, gedämpftes Papier `#b8ae95`, Rot `#b9361f`, helles Rot für Gegner `#ff6a4a`, Ocker `#dcae3f`.

**Schrift:** Rokkitt für Namen, Zahlen und Tasten, Libre Franklin für Text.

**Goldnaht:** Eine gezackte, ockerfarben gedruckte Linie unter dem Waffennamen.

**Stärken**
- Die deutlichste Rangordnung: Die Ansage des Bosses ist das einzige große Papierfeld und fällt sofort auf.
- Am billigsten in Unreal. Fast alles sind einfarbige Rechtecke, dazu eine Schraffur.
- Passt zum Ton der Rekrutierungswerbung und zum Plakatstil.
- Übersteht die Kompression eines Streams am besten, weil es keine feinen Verläufe gibt.
- Libre Franklin ist die am leichtesten lesbare Textschrift der drei.

**Schwächen**
- Die harten schwarzen Kästen wirken vor dem Ölgemälde am stärksten wie aufgeklebt.
- Am wenigsten "Metall". Die Verbindung zur Rüstung und zur Marke ist schwächer.
- Die breite Plakatschrift braucht Platz. Die Zeile mit der Seele ist eng.
- Rokkitt hat keine gleich breiten Ziffern. Jede laufende Zahl braucht in Unreal feste Ziffernbreite.
- Rot steht für Gegner und für "jetzt handeln". Das hält nur, weil die Formen sich unterscheiden.

## C: Brass Sight

**Idee:** Kein Feld und kein Rahmen. Dünne Messinglinien, Kreise und Teilstriche liegen direkt auf dem Bild, wie die Gravur in einem Visier. Fähigkeiten sind Ringe an einer Linie, die Abklingzeit läuft als Ring ab.

**Farben:** Licht `#fbf2d8`, Messing `#e2bd62`, gedämpftes Messing `#b3975a`, Alarm `#ff8a5c`, Gegner `#ff7352`, Gold für das Questziel `#ffd56a`, Rauch `#080705`.

**Schrift:** Marcellus für Namen, Alegreya Sans für Text und alle Ziffern.

**Goldnaht:** Die Messlinie der Seele ist hier eine unregelmäßige goldene Haarlinie.

**Stärken**
- Am meisten Luft. Das Bild bleibt am stärksten sichtbar.
- Am ruhigsten im Nest. Dort sieht man fast nur Linien und Licht.
- Eigenständig: sieht weder nach den drei Vorbildern noch nach einem üblichen Science-Fiction-Interface aus.
- Die Ringe für Abklingzeit und die Messlinien sind sehr schnell zu lesen.

**Schwächen**
- Im hellen Dschungel geht es nicht ohne Hilfe. Hinter jeder Textgruppe liegt ein weicher dunkler Rauchfleck mit etwa 86 Prozent Deckung. Damit ist die Richtung dort deutlich weniger rahmenlos als gedacht, und die Flecken sind als dunkle Streifen zu sehen.
- Dünne Linien leiden als erste unter der Kompression eines Streams. Bei 720p sind sie noch da, aber fein.
- Die Rangordnung ist am flachsten. Die Ansage des Bosses fällt weniger auf als in A und B.
- Die Serifenschrift kann nach Fantasy aussehen und liegt am weitesten vom rauen Militärton weg.
- Ringe und Teilstriche brauchen in Unreal je ein kleines Material. Das ist machbar, aber mehr Arbeit als Rechtecke.

## Gemessen

Gemessen mit `pruefen.mjs` an den sechs Bildern: die Farbe der Schrift gegen die Bildpunkte direkt hinter den Buchstaben, ohne Schriftschatten und ohne Kontur. Angegeben ist der schlechteste einzelne Bildpunkt je Bild.

| Richtung | Dschungel | Nest | Schlechteste Stelle |
| --- | --- | --- | --- |
| A | 4,83 : 1 | 4,83 : 1 | Dunkle Tastenziffer auf dem Messingschild des nächsten Kombo-Schritts |
| B | 4,64 : 1 | 4,64 : 1 | Papierfarbene Schrift auf Rot ("Next") |
| C | 5,52 : 1 | 7,05 : 1 | Gedämpftes Messing auf Rauch (Kanalname im Chat, Schrägstrich bei der Seele) |

- Kleinste Schrift: 16 Pixel in A und B (Tasten im Waffenblock, Zähler), 18 Pixel in C. Alles Wichtige hat mindestens 18.
- Schadenszahlen stehen frei im Bild und haben eine dunkle Kontur. Ohne Kontur gemessen liegt die schlechteste bei 4,13 : 1 (A, Nest, "164"), alle anderen über 5.
- Nicht gemessen: Linien, Balken und Symbole. Sie haben einen dunklen Rand oder Grund, wurden aber nur mit dem Auge geprüft.
- Die 720p-Prüfung lief an verkleinerten und stark komprimierten Kopien (JPEG, Qualität 45), nicht an einem echten Stream.

## Für Unreal

| Teil | A | B | C |
| --- | --- | --- | --- |
| Grundfläche | 9-Slice-Platte mit gekappten Ecken | Einfarbige Box | Weicher Verlaufsfleck, 9-Slice |
| Balken | Fassung plus gekacheltes Plättchen | Box plus Schraffur-Kachel | Linie plus Teilstrich-Kachel |
| Abklingzeit | Blende von oben | Schraffur von oben | Ring mit Winkel-Maske |
| Symbole | Masken, gefüllt | Masken, gefüllt | Dieselben Formen als Umriss, eigene Masken |
| Kleine Texturen | Platte, Rauschen, Plättchen, Niete, Naht | Schraffur, Naht | Fleck, Ring, Teilstriche, Naht |

In der Vorschau sind die gekappten Ecken mit `clip-path` gebaut und die Naht als SVG. Kein Weichzeichnen des Hintergrunds, keine Filter außer einem einfachen Schatten unter Linien in C.

## Quelldateien

| Datei | Inhalt |
| --- | --- |
| `inhalt.js` | Inhalt beider Szenen, Aufbau aller Blöcke, das sanfte Ticken |
| `symbole.js` | Alle Symbole als eigene Vektorformen |
| `layout.css` | Ort und Größe jedes Blocks, ohne Farben |
| `stil-a.css`, `stil-b.css`, `stil-c.css` | Die drei Richtungen |
| `schriften.css`, `seite.css`, `seite.js`, `seite.html` | Schriften und der Rahmen der Vorschau |
| `bauen.mjs` | Baut `index.html` (lädt die Dateien daneben) und `vorschau.html` (eine Datei, alles eingebettet) |
| `aufnehmen.mjs`, `pruefen.mjs` | Nehmen die sechs Bilder auf und messen den Kontrast. Brauchen Playwright von außerhalb des Repos |
| `hintergrund/` | Die beiden Spielbilder als JPEG in 1920 x 1080 |
