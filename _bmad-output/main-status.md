# Status Main

Stand 2027-01-01 20:40 UTC, Start der spielbezogenen Arbeit: 06:00 UTC.

## Grundlage

- [Originalnachricht des Users](brainstorm-ai-game-jam-2027/grundlage-originalnachricht.md): wörtliche Grundlage des Spiels
- [Brainstorming-Log](brainstorm-ai-game-jam-2027/ideas.md): spätere Entscheidungen. Bei Widersprüchen gilt die neuere Aussage des Users.

## Feste Entscheidungen

- Third-Person-Shooter mit MMO-Gefühl im Geist von Tabula Rasa, eigene Welt und eigene Waffen.
- Das Gameplay muss absolut genial sein, vor allem das Schießen. Direkt danach kommt die Story.
- Einstieg zwischen Präzision und Run and Gun, danach die schwere Waffe.
- Kern der Kirche: Nichts wird mit einer Seele geboren, sie wird durch Dienst verdient. Verfall ist Sünde.
- Beim ersten Erleben nur Hype, beim genauen Hinsehen "oh, uff". Brutalität bleibt implizit.
- Allein komplett durchspielbar, trotzdem spürt man andere Spieler.
- Mehrspieler: echtes MMO mit Server und Client wie bei World of Warcraft, möglichst viele Spieler auf einer Karte, mehr als 40. Dungeons haben eine feste Gruppengröße.
- Die Welt groß denken, für den Jam mit der Befreiung des Gebäudes anfangen.
- Name des Spiels, **vorläufig**: **Down Comes Heaven**. Im Jam-Portal damit noch nichts festlegen.
- Name der Kirche: **Cult of the First Engine**. Gewänder, Symbole und Sprache klar von Warhammer absetzen.
- Erster Planet: Der Kult nennt ihn **Clemency** (Gnade). Sein alter Name **Orisune** steht in den Ruinen der Hochkultur.
- Slogan: **"Why wait for Heaven? Enlist today."** Die Kirche wirbt ernst gemeint wie auf einem Rekrutierungsplakat.
- Bildsprache: Das Titelbild ist ein düsteres Ölgemälde mit Lichtstrahlen und Flotte. Der gezeichnete Propagandaplakat-Stil bleibt für Plakate und Propaganda in der Spielwelt. Die Vietnamkrieg-Stimmung gilt nur für die Demo auf dem Dschungelplaneten. Keine einäugigen, albern wirkenden Helme.
- Kurzname **DCH**. Zeichen: zwei Erkennungsmarken, eine intakt, eine gebrochen und mit Gold geflickt. Die Goldnaht kann als Zeichen des Cult wiederkehren.
- Abzeichen: gestickte Missionspatches als Erfolge nach größeren Abschnitten, für den Demo-Abschluss und später je Planet. Gesperrte zeigen, was noch kommt, und zählen nicht zum Fortschritt der Demo. Kommt nach dem Kern.
- Schießen: in Bewegung trifft man gut, Zielen macht mehr Schaden. Zwei Waffensätze, die Pistole hat unendlich Munition, die schwere Waffe gehört einem dauerhaft.
- Waffen im Jam: Sturmgewehr, Maschinenpistole, Scharfschützengewehr, Schrotflinte, schweres Maschinengewehr und mehrere Pistolen. Die Maschinenpistole gehört zu einer Schurkenklasse.
- Treffer: wuchtig, Kreaturen platzen auf, Flüssigkeit nie rot, bei Menschen nie Verletzungen. Mehr Blut erst nach dem Jam.
- Seele ist die Seltenheitsstufe einer Waffe. Abschüsse lassen sie aufsteigen.
- Höhepunkt: große Welle, dann das Nest mit der Brutmutter. Allein mit fünf KI-Begleitern oder zu sechst.
- Demo-Region **The Lenience**, etwa 1,5 mal 1,5 Kilometer: Soft Landing, Post Relief (Outpost), Gratitude Road, The Restful Mire, Mount Courtesy, Under Relief (Nest). In der Ferne die Stadt Forbearance. Der Cult gibt schlimmen Orten freundliche Namen, die Soldaten sagen nur road, swamp und hill.
- Offene, zusammenhängende Welt. Am Outpost gibt es Phasen, in der Gruppe gilt die des Gruppenleiters.
- Story: Der Trupp ist sechs Leute Verstärkung für einen ganzen Planeten. Der Spieler heißt Spare und spricht nicht. In der großen Welle fällt Calder, sein Gewehr und sein Name gehen an den Nächsten. Im Nest begleitet einen der eigene Trupp.
- Erste Maschine: Es gibt sie, sie wird angebetet, seit Tausenden von Jahren hat sie niemand gesehen.
- Engine: Unreal 5.9, erst drei Wochen alt. Der Mac braucht dieselbe Version, bevor er das Projekt öffnet. Ein einziges, eigenständiges ZIP, kein Nachladen.
- Die Waffe bestimmt die Klasse. Fähigkeiten kommen aus Skillpunkten, Tasten 1 bis 9 frei belegbar, dazu Waffenfähigkeit und Kombos. Ein großer Skilltree für alle, von außen nach innen.
- Interface: zwei schlichte Entwürfe "Linie" (Voreinstellung) und "Leiste", dazu gemalte Anzeigen zum Mischen. Ein Schuss ist da oder weg, nichts schrumpft. Menüs gemalt. Keine Pause. Controller werden unterstützt.
- Sprachausgabe Deutsch und Englisch, Untertitel zusätzlich in etwa 17 Sprachen.
- Berufe im Jam: Bergbau, Engineering, Analyse mit Ausgrabungen.
- **Reihenfolge:** Fähigkeiten, Skilltree, Berufe und die übrigen Gegner kommen erst nach dem fertigen Kern.
- Ziel rund 100 Gegner, gebaut in Stufen. Aussehen nah an der Wirkung von Helldivers, aber eigene Entwürfe.

## Threads

| Thema | Ordner | Stand |
| --- | --- | --- |
| Slogan | `slogan/` | **Fertig, vom User entschieden** |
| Namensfindung | `name/` | **Fertig**, Kirche und Planet benannt. Der Spielname bleibt vorläufig |
| Spieldetails | `spieldetails/` | **Fertig**, vom User freigegeben. Zuletzt dazu: Räume der unteren Ebene und des Nests, Karte und Ortsnamen. Werte, Zeiten und Maße müssen durch Probespielen bestätigt werden |
| Concept Art: Welt | `concept-art-welt/` | Stimmung und Formen vom User bestätigt: `03-innenhof.webp`, `10-dichter-hof.webp`, `14-nest.webp`, `17-sumpfland.webp`. Richtung für den Vorposten: `07-zentrale-stellung.webp`. Prüft gerade freie Modelle. Einzelvorlagen folgen nach der Karte |
| Karte | `karte/clemency.md`, `karte/ebenen.json` | **Vom User für den ersten Einbau freigegeben.** Echte Draufsichten der gebauten Welt statt gemaltem Atlas, Mausrad vom Planeten bis zur Minimap, automatischer Wechsel nach Raum und Stockwerk. Spielwelt 12 x 10 km inklusive Meer, Demo 1,5 x 1,5 km |
| Interface-Design | `interface/ansehen/vorschau.html`, `interface/questbuch/vorschau.html` | **Figur, Tasche, Ansehen, Waffenumbau, Questbuch, Kartenfenster, Gebietsname sowie Brille und Gerät vom User freigegeben, für den Moment. Gespräch, Tod mit Rettungsdrohne und Ende mit Abspann ebenfalls freigegeben.** Visiere und Anbauteile sind nur Testmodelle und für Spiel, Trailer und Spielseite gesperrt. **Beim User: Charakter-Editor**, `interface/charakter-editor/`. Ersetzt die einfache Auswahl. Danach "Edit interface", letzter Teil vom Kern |
| Story und Quests | `story/` | **Fertig**, vom User freigegeben: neun Hauptquests, neuer Pflichtteil H2b, 50 Nebenquests, 6 wiederholbare Aufträge, 8 Ereignisse. Gebaut werden zuerst nur die Hauptquests des Kerns und H2b |
| Concept Art: Figuren und Gegner | `concept-art-figuren/` | **Brutmutter, Rüstungen und Hirte bestätigt. Tender Ovid in weißer Robe mit großem Hut gefällt dem User**, `ovid-04.webp`, ebenso die Richtung der Nebenfiguren, `npc-02.webp`, und der sechs Alltagsrollen, `npc-03.webp`. Nur Ovid trägt Weiß, keine christlichen Zeichen. **Übergeben, Thread abgelegt** |
| Concept Art: Titel und Logo | `concept-art-titel/` | **Vorläufig fertig**, vom User bestätigt. Titelbild `relikt-dch.webp`, Schriftzug `titel-marken.png`, Spielsymbol `zeichen-11.png`, Abzeichen `clemency-4.webp`. Reinzeichnung nach den 3D-Modellen |
| Wissen zu Bild- und Videogeneratoren | nur lokal | **Fertig**, Leitfaden an Concept Art gegeben |
| 3D-Pflanzen | `pflanzen/ufer.md`, `pflanzen/aufsitzer.md` auf Branch `jam/pflanzen` | **Drei Alienpilze, drei Pflanzen auf den Bäumen und tiefere Rinde für alle zehn Baumfamilien fertig, 791b8cf.** Waldtest mit 200 Bäumen liegt bereit, 59ee1a3, Anleitung `pflanzen/einbau.md`. User: auch die anderen Bäume brauchen diese Überarbeitung. **Neue Kronen für alle 80 Bäume fertig, e0e3625**, Anleitung `pflanzen/baumkronen.md`. Korrekturen an Farbe, Rindennähten und Ansätzen fertig, 71756e4. **Neuer Schirmbaum mit verwachsenen Wurzeln, 835747a, von Main als Verfahren für alle Familien freigegeben**, Anleitung `pflanzen/schirm.md`. Die früheren Stämme ea1e773 bis 6636fd4 sind nur Zwischenstände. **Schlanke Fassung ohne sichtbaren Unterschied aus 3 m und neuer Hohlstamm fertig, 6ee0a35**, 3,2 und 3,4 MB, Anleitung `pflanzen/waldholz.md`. **Alle zehn Familien fertig, b37429b**, Holz zusammen 18,6 MB vor dem Packen. **Neue Karte mit eigenen Rinden, zweiten Formen und neuem Waldtest fertig, 026aeb8**, Anleitung `pflanzen/hain.md`. Neben dem bestätigten Bild `17-sumpfland.webp` ist der Boden noch viel zu leer. **Probe 40 × 40 m mit dichtem Unterholz fertig, f44feaf**, Anleitung `pflanzen/sumpf.md`, von Main als Richtung freigegeben, beim User. **Ganze Kernkarte auf dem echten Gelände gefüllt, 83992f8**, 44.473 Gruppen in 368 KB, Anleitung `pflanzen/kernwald.md`. **Blick vom Dach, Nebel und Einbauskript fertig, a66cb72**, Anleitung `pflanzen/einbau-kernwald.md`. 73 MB Rohdaten, gepackte Größe offen. **Neu vom User:** Dachansicht wirkt symmetrisch und zu licht, Unterholz zu einheitlich, Wege "sehen scheiße aus", alles zu flach. **Vier Arten echter 3D-Wege, ungleiche Baumgruppen, acht neue Unterholzarten und Nebel, 183cb813. User: "gefällt es deutlich, deutlich besser jetzt"**, `pflanzen/bilder/Wege.webp` und `Dachvergleich.webp`. 97 MB Rohdaten bei einem Ziel von 60 MB gepackt. **Gras in Inseln und bewachsener Lehmweg fertig, f716508**, 98,7 MB roh, Liste der größten Dateien in `pflanzen/groessen.md`. **Beim User: befestigte Militärstraße mit Lampen am Haupteingang in zwei Zuständen, Oststraße, Tierpfade und Fahrspur für Trucks, c6d927a**, `pflanzen/zufahrt.md`, 103,9 MB roh. **Läuft:** bessere Pflanzen am Tierpfad, Boden als Unreal-Material, kleinere Wegteile. 560.000 Pflanzen auf hoch mit höchstens 78.000 gleichzeitig vor Sichtkegel. Import und Leistung misst Bau und Test |
| Technik und Engine | `technik/` auf Branch `jam/technik` | **Schießgefühl vom User angenommen: "ist gut denke ich".** **Ansicht beim Zielen entschieden.** Lesbares Testmenü, stillstehende Gegner und Unverwundbarkeit für den Schießraum sind geschrieben, e4d1cfb. Technik baut und prüft sie gerade selbst, solange Bau und Test pausiert. OutpostCharacter und OutpostMovement sind an die Programmierung abgegeben |
| 3D-Modelle | `modelle/` auf Branch `jam/modelle` | **Beim User: neuer Helm von 01 Mittel für die Ansicht aus 50 cm, d31269f, matte Schale mit glänzendem Visier. Ersetzt die Fassungen 4021e91 und 14aca53. Dazu das Referenz-Visier Marksman Prism 4x, e2385e3.** Nach seinem Ja alle Rüstungen und die übrigen Visiere. **Brutmutter, Probe f66a77e, und Rettungsdrohne: User findet beide "eigentlich ziemlich gut".** Grobe Form des ganzen Körpers folgt nach The Porter. **Rettungsdrohne fertig, 6401d24**, von Main für den Einbau freigegeben. **The Porter, zweite Fassung, vollständig und überarbeitet, f67c998**, 16,2 MB vor dem Packen, beim User. **Körpertest mit einem Rüstungsset bestanden, 4923077:** weiblich und männlich, 1,55 bis 2,05 m, rund 3,1 MB je Set vor dem Packen. **Ganze Brutmutter mit Skelett, 19 Bewegungen und Sturz fertig, d4efeef**, 27,1 MB vor dem Packen, von Main für den Einbau freigegeben, Aussehen beim User. **Günstige Fassung des Eileibs fertig, 3ef47a3**, aus Spielerentfernung fast gleich. **Probe für Köpfe und Haare, 9a1d910:** Technik angenommen, rund 2 MB je Kopf, Gesichter noch wie Schaufensterpuppen. Eigene Köpfe oder MetaHuman entscheidet der Test in Unreal. **Läuft:** Patience und Schrotflinte als Spieldateien. Zehn Waffenentwürfe liegen beim User |
| 3D-Welt | `welt-modelle/ausbau.md` auf Branch `jam/welt` | **Alle Räume in neuer Qualität fertig, 6042985**, 169 Modelle, geschätzt 71 bis 130 MB ohne Pflanzen. User: "good enough für den Moment". **Neuer Wunsch des Users: Jede Lampe, auch Kerzen und Treppenlichter, gibt echtes Licht, 69a7811. Nachthimmel und Fernziele fürs Ende fertig, 28cf390, Anleitung `welt-modelle/dach.md`. Zweite Probe für Tender Ovid, 60f57fb, liegt beim User. Proben für Hobday und Lowe ebenfalls, 138e818. **Gelände für das Kerngebiet fertig, 0f32cc6.** **Lückenliste für den Spielkern fertig, 8ca77f8**, `welt-modelle/kernliste.md`. **Reparaturen, Aufhebbares, Welle und Übergabe als erste Fassung fertig, 8220537**, mit Zuständen für die Quests. **Auch Räume 2 und 3, Aufzug, Nestgang, Dachweg, Trucks und Planet sind gebaut, zweiter Durchgang mit besserem Licht cfee3d0. Im Kern ist keine graue Strecke mehr übrig.** Beide Sonnen als Aufstellung fertig. **Der Ring im Nest bricht beim Sturz der Brutmutter, 8c1c2b6**, Flugbahn berührt sie nicht mehr, mit Trümmern abseits der Schutzplätze. **Letzte Kernteile fertig, 24bbfc8:** Schweißplatz, Werkzeug, Verbandskästen, Eierschalen und die ferne Brücke. Die Lückenliste des Kerns ist geschlossen. **Truck mit getrennten Rädern fertig, 668e8f3.** Jetzt dritte Fassung der Wurzeln im Nest, danach die Liste der größten Dateien. Welt roh 132,7 MB. Bilder und Messwerte aus Unreal fehlen noch |
| 3D-Gegner | `gegner-3d/` auf Branch `jam/gegner-3d` | **Neu seit 22:31 UTC**, weil 3D-Modelle voll ist. **Hirte fertig mit neun Bewegungen und drei Stufen, 702bbb2**, von Main für den Einbau freigegeben, Aussehen beim User. Auf 50 m klar zu erkennen, Kapsel mit echtem Licht. **Schütze fertig mit zehn Bewegungen, c361d76**, zusammen mit dem Hirten 15 MB vor dem Packen, Aussehen beim User. **Läufer fertig in drei Arten, 98ad0af**, gleiche 51 Knochen wie bisher, Aussehen beim User. **Läuft:** Spucker |
| Drohnen | `spieldetails/drohnen.md`, `drohnen/` auf Branch `jam/drohnen` | **Neu, Wunsch des Users am 2027-01-01.** Rund 30 herstellbare Drohnen, besondere als Questbelohnung, dazu wechselnder Flugverkehr in der Welt: Patrouillen und Fracht. Baukasten mit 3 bis 12 Rotoren, Flugzeugen und Bewaffnung. **Plan fertig, 317ca38**, `spieldetails/drohnen.md`: 30 Baupläne, fünf Questbelohnungen, Baukasten, gemeinsamer Tagesplan für den Verkehr. **User wählt Mote, Telltale, Sextant, Watchbill, Towline und Skim** ("1,2,4,6,9,10") und an der Werkbank: "Bauplan wählen und passende Teile tauschen". **Neu vom User:** Alle sehen sich zu ähnlich, jedes Anbauteil braucht 8 bis 10 Varianten, auch Gesichter, Antennen und Rotoren. **Beim User: Baukasten mit 100 Teilen in zehn Gruppen und zwölf neue Kombinationen, 8626b11**, `drohnen/baukasten.webp`, `drohnen/flotte.webp`. **User:** "Die fühlt sich besser", aber der futuristische Ton fehlt, großer Teil noch einmal überarbeiten. Waffen sollen unsere eigenen Waffenentwürfe sein, unten montiert, Wirkung wie Helldivers und 40k. Zur dritten Auswahl: "jetzt schon deutlich besser, in die Richtung, die ich gerne haben möchte", aber der Antrieb sieht noch zu sehr nach heutigen Drohnen aus. **Vier neue Antriebe ohne Propeller, 96debb6**, `drohnen/duesen-und-trommeln.webp` und `segel-und-kolben.webp`: Watchbill mit Vektordüsen, Sextant mit Gebetstrommeln, Skim mit Feldsegeln, Towline mit Hubkammern. **User: "ja" zur Richtung ohne Propeller.** **Zehn Antriebsformen fertig, 5be39ab**, `drohnen/antriebe.webp`. **Watchbill als erste vollständige Spieldatei fertig, 4471e03**, fünf Flugbewegungen, 4,6 MB vor dem Packen, Vorlage für alle weiteren. **Sextant, 1124986, Skim, 13e6de5, und Towline, c3b5acd, fertig**, alle vier zusammen 13,3 MB vor dem Packen. **Elf Fernformen für den Himmel fertig, fefda57**, Anschluss bei der Programmierung. Läuft: Mote und Telltale. Vorläufig bis 40 MB gepackt. |
| Unreal-Funktionen nutzen | `technik/unreal-funktionen.md`, `technik/unreal-anleitungen.md` | fertig: Entscheidung je Funktion, Lizenzen, elf Aufträge U1 bis U11, Anleitungen aus 37 Videos |
| Quests und Dialoge programmieren | Branch `jam/quests` | **Alle 14 Funde bearbeitet, Kernteile, Gesprächsablauf und Fernziele geschrieben, f19e622. Kernteile angeschlossen, 6477b1b. H1 bis H9 mit Tod und Laden durchgegangen, vier Hänger behoben, 44aceb6.** Nicht kompiliert. Zehn Funde aus der Prüfung von a736475 behoben, faa57d6. Jetzt die letzten Kernteile auslösen |
| Grok testen | Branch `jam/grok-test`, Commit a250b9c, Bericht `grok-test/README.md` | **fertig.** Code gegenlesen: brauchbar, zwei echte Funde, eine falsche Erstlesart. Monsterbilder: gute Stimmung, aber andere Ansichten derselben Figur stimmen nicht. 3D: deutlich schlechter als unser Stand. Einsatz nur als zusätzlicher Gegenleser, höchstens für erste Ideen zu Monstern. Der Branch wird nicht übernommen |
| Bau und Test | Branch `jam/bau` | **Importe für Welt, The Porter und Rettungsdrohne vorbereitet und trocken geprüft, dazu Brutmutter, Hirte und der brechende Ring, 68c63d4.** Vierter gemeinsamer Stand übernommen, 6612db6 folgt. Wartet auf den Bau-PC, dort ist seit 20:52 UTC eine Vollbild-Anwendung offen |
| Menüs programmieren | Branch `jam/menue` | **Tonliste, Grafikstufen, Tod, Gespräch und Ende geschrieben, alle 14 Funde der Gegenprüfung behoben, b544143. M1 geschrieben, 9e23d8e:** Bossleiste, Wellenanzeige, Hinweise für die ersten Minuten, Bedienung nur mit Controller, 1280 × 720, Texttest. Nicht kompiliert. Drei Funde aus der Prüfung von a736475 behoben, 6a48443. Jetzt fahrende Trucks, `technik/auftrag-trucks.md` |
| Programmierung | Branch `jam/spiel` | **Sichtbare Spielfigur mit Waffe, Bewegung und Griff geschrieben, 323eda2**, auch für Begleiter und Bewohner, 129 automatische Tests. Nicht kompiliert, Gegenprüfung läuft. **Prüfung des vierten gemeinsamen Stands a736475: sechs Kompilierfehler und 15 Funde**, verteilt an Programmierung, Quests, Menüs und Gegner. **Kompilierfehler, Spielfigur, feste Eingänge für die Bosse und Gras am Weg behoben, 9aa661f. Fünfter gemeinsamer Stand aus allen Branches, 28441c8**, 142 Tests, nicht kompiliert, **Gegenprüfung läuft.** Jetzt Patience und Reparaturbonus an den Waffen, Raumklang der Schüsse. Reine Schusszeit der Bosse nur rund 27 und 48 Sekunden bei 7.000 und 15.500 Leben, Ziel sind 2 und 3 Minuten: im ersten spielbaren Bau messen |
| Gegner programmieren | Branch `jam/gegner` | **Echtes Käfermodell, Boss-Neustart und die Funde der Gegenprüfung bearbeitet, aad18fb. Sturz der Brutmutter mit Ringbruch und sicheren Plätzen geschrieben, fd0c456.** Nicht kompiliert. Brutmutter, Munitionskisten in den Bossräumen und Hirte angeschlossen, c7fb915. Jetzt The Porter |

## Nächste Schritte

Main geht diese Liste nach jeder Übergabe und bei jeder Kontrolle durch.

| Schritt | Voraussetzung | Stand |
| --- | --- | --- |
| 3D: Rüstungen verkleinern | Grundkörper, 01 und 05 fertig | Größe erreicht. Aussehen in der Nähe wird am Helm verbessert |
| 3D: Körper für den Charakter-Editor, Test mit einem Rüstungsset | Umfang vom User vorgegeben | **Körpertest bestanden, 4923077:** weiblich und männlich, dünn, schwer, muskulös, Größe 1,55 bis 2,05 m. Probe für Köpfe und Haare, 9a1d910: Technik gut, Aussehen nicht. Wartet auf den Vergleich mit MetaHuman in Unreal |
| 3D: Alle 36 Rüstungen | Härtetest bestanden, Ja des Users zur Qualität am Helm, Packversuch in Unreal, Test mit verschiedenen Körpern | wartet. Rechnung vor dem Packen bei 60.000 Dreiecken je Rüstung: rund 4,6 MB je Rüstung, 12 Stück zusammen 63 MB, 36 Stück 174 MB. Die feinen Details des Helms aus d31269f kommen dafür in die Oberflächenbilder. Anzahl und Budget entscheidet Main nach der Messung im gepackten Spiel |
| U1 bis U3: Waffengriff, Oberflächen, Rüstungswechsel | Importtest 6a, Spare mit Grundkörper und zwei Sets | Für U1 liegen die Griffpunkte bereit: `Spare.json` und `Rifle.json` auf `jam/modelle`, Commit ff57276, Anleitung in `modelle/stand.md`. Wartet auf Bau-PC, danach Neon |
| U4: MetaHuman-Kopf testen, zuerst Garrity | U3. Rohdaten der Köpfe nie ins öffentliche Repo und nie an Bildmodelle | wartet |
| Bewegungen für Spare und NPCs | Generator in Unreal 5.9 (NVIDIA Kimodo, experimentell). Zugang bei Hugging Face zu Meta-Llama-3-8B-Instruct, Bau-PC frei | Lizenz laut Recherche in Ordnung, 12 GB Grafikspeicher reichen voraussichtlich. Wartet auf den Zugang durch den User und auf den Bau-PC. Waffengriff, Nachladen, Treffer und Sterben entstehen in Control Rig |
| Läufer, Spucker und Porter in Unreal importieren | Auftrag 6a, Stand fce1c47, 51 Knochen | Skript in Arbeit, wartet auf den Bau-PC |
| 3D: Spare und Trupp | Einzelansichten nach `trupp-06.png` | danach, Ansichten macht der 3D-Thread |
| 3D: The Porter und Spucker, zweite Fassung | erste Fassung gebaut | **The Porter vollständig, f67c998.** Spucker und Läufer bei 3D-Gegner. Porter braucht wuchtigere Beine, geschichtete Platten und ein richtiges Gesicht wie auf der Vorlage |
| 3D: Hirte und Schütze | Entwürfe bestätigt: `hirte-b-01.webp` für Körper, Gesicht und Rüstung, Stab laut `concept-art-figuren/entscheidungen.md`, Schütze in `volk-waffen-01.webp` | **läuft** bei 3D-Gegner |
| 3D: Tender Ovid und die Bewohner | Richtung vom User bestätigt: `ovid-04.webp`, `npc-02.webp`, `npc-03.webp`, Hinweise in `concept-art-figuren/entscheidungen.md` | **Zweite Probe für Ovid, 60f57fb**: Hut und Oberkörper, 60.864 Dreiecke, 3 MB Modell und 1,9 MB Bilder. Ganze Figur nach dem Ja des Users. **Erste Proben für Hobday und Lowe, 138e818**, beim User. Für die zweite Fassung: mehr Falten, schmaler, Lowes Jacke sichtbar zu groß. Danach die übrigen Figuren der Hauptquests. Die sechs Alltagsrollen als Baukasten mit wechselnden Gesichtern, Frisuren und Farben. Köpfe hängen an U4 |
| 3D: Gelände im Kerngebiet | `karte/karte.md`, `kern-hain.json` auf `jam/pflanzen` | bisher gab es keins. **fertig, 0f32cc6**, jetzt mit Kuppen, Böschungen und Hohlwegen: 28 Kacheln mit Kollision, Wasser, Fernberge, 8,3 MB vor dem Packen, Anleitung `welt-modelle/gelaende.md`. Einbau bei Bau und Test. Die Wege darauf baut 3D-Pflanzen |
| 3D: Nest, dritte Fassung | keine | **läuft** bei 3D-Welt: gewachsene Wurzeln statt glatter Bretter, Licht passend zur neuen Brutmutter |
| Gespeicherte Karte `TheLenience` anlegen, Räume weiter aus der Textdatei laden | Aufträge 2 und 3 laufen | vor U6, danach Neon. Abgrenzung in `technik/auftraege.md` |
| U6 und U7: Wald mit PCG, Wind, Durchlaufen, Schwebewesen | graue Räume laufen, Platzierung `kern.json` auf `jam/pflanzen` bereit, Vorgaben in `concept-art-welt/3d/arten/bewegung.md` | wartet auf den Bau-PC und den Importtest |
| U5, U8 bis U11: Käferfüße, Licht, Ton, Masse, Editorhilfe | siehe `technik/unreal-funktionen.md` | danach |
| 3D: Bulldozer und Baumsturz | keine Bildvorlage nötig | beide gebaut, die Szene entsteht in Unreal mit den Aufträgen zur lebendigen Welt |
| 3D: Pflanzenbaukasten | alle 25 Arten gebaut | fertig, 140 Formen. Offen: Import, Glanz, Stufenwechsel, Größe im Spiel |
| Aufträge 1, 2, 3, 5, 6a: Packen, graue Räume, Laufwege, Lasttest, Importtest | Engine gebaut, Bau-PC frei | Alles geschrieben, 2 und 3 laufen. Offen auf dem Bau-PC: Packlauf, 300 wache Gegner, Importtest, Lasttest. Der PC gehört gerade der Technik |
| Pflanzen in Unreal vergleichen: fertiges Modell gegen Bausteinliste | Auftrag 6a, Testpaket auf `jam/pflanzen`, Commit aba64b1. Neu und wichtiger: Waldtest 026aeb8, `pflanzen/hain.md`, klassische Stufen gegen Nanite. Ersetzt 59ee1a3 | wartet auf den Bau-PC |
| Schießraum spielen, dritte Runde | 7361612 geprüft | **Ansicht vom User entschieden.** Technik baut für die Testfassung noch ein lesbares Menü mit Escape und Maus und stillstehende Gegner, nur auf `jam/technik` |
| Z2: Ansicht beim Zielen | `technik/auftrag-ansicht.md` | geschrieben, 7f0bed2. Offen beim User: Fadenkreuz beim Zielen ohne Visier |
| Auftrag 4: Spucker, Hirte, Schütze, Gruppenverhalten | Schießgefühl angenommen | **läuft** in neuem Thread auf `jam/gegner` |
| Auftrag 6b, Gegner: echtes Modell für den Läufer | importiert | **läuft** bei den Gegnern |
| Auftrag 6b mit U1: Spielfigur, Waffe und Waffengriff. U9: Raumklang der Schüsse | Packversuch mit den Rüstungen, Ja zum Helm | Figur und Waffengriff **laufen** bei der Programmierung mit dem vorhandenen Modell. Neue Rüstungen und Körperformen warten auf den User |
| Lebendige Welt: Arbeitsszenen und Patrouillen (L1) | Arbeitsplätze im Hof sind festgelegt, Laufwege funktionieren | geschrieben mit Platzhalterfiguren, 0d56e9d, wird gegengelesen. Echte Figuren und Bewegungen folgen |
| Interface in Unreal: "Linie", Karte, Menüs, danach Figur, Tasche und Ansehen (Auftrag I4) | Entwürfe bestätigt, Engine gebaut | "Linie", Karte und Menüs (I3) geschrieben, Korrekturen an I3 laufen, danach I4b |
| I5: Questbuch, Kartenfenster, Gebietsname, Brille und Gerät in Unreal | I4b, Questdaten | geschrieben, f3b3356, wird zusammengeführt |
| I6: Gespräch, Tod mit Rettungsdrohne, Ende in Unreal | vom User freigegeben, `interface/auftrag-i6.md` | **geschrieben und gegengelesen**, 7eca901 und b544143. Test im gebauten Spiel steht aus |
| 3D: Rettungsdrohne mit Serum | Vorlage `interface/gespraech-drohne/bilder-roh/drohne.png` | **fertig, 6401d24**: 39.200 Dreiecke, 3,2 MB, vier Bewegungen. Einbau gehört zu I6b |
| 3D: Nachthimmel, Stadt mit einem Licht, Mine, drei Anflugringe | Ablauf des Endes freigegeben | **fertig, 28cf390**. Umschaltung im Spiel gehört zu I6c |
| Sechs Aufnahmen für den Abspann | Spiel läuft sauber | bei Bau und Test, später |
| T1: Ton im ganzen Spiel, eigene erzeugte Geräusche | keine | geschrieben, 64 Klänge, Laden der Liste behoben, ff783a4. Im Spiel noch nicht gehört |
| Q2: Spiel-Bot, misst Spielzeit und Hänger | gemeinsamer Spielstand | **läuft** bei den Quests |
| Zielen durch das Visier (Auftrag Z1) | `jam/bau` zusammengeführt | bei der Programmierung nach den Anzeigewerten, danach Test im Schießraum |
| 3D: Referenz-Visier Marksman Prism auf dem Sturmgewehr | keine | **fertig, e2385e3, liegt beim User.** Danach die übrigen Visiere |
| Q1: Quests, Dialoge, große Welle | Story fertig, Kernkarte läuft | geschrieben und gegengelesen, **Korrekturen laufen**. Danach zweite Gegenprüfung. The Porter und Brutmutter vorerst als zäher Ersatzgegner |
| `jam/quests` und `jam/menue` mit `jam/spiel` zusammenführen und kompilieren | beide fertig, Gegenprüfung | **läuft** bei der Programmierung, danach Gesamtbau |
| W1: echte Welt und Pflanzen laden | `welt-modelle/einbau.md`, `pflanzen/README.md`, Importwerkzeug | geschrieben, gegengelesen und korrigiert, Commit ec3a02b. Erster Import folgt auf dem Bau-PC |
| W3: Jede Lampe gibt echtes Licht | `technik/auftrag-licht.md`, neue Lichtliste auf `jam/welt` | **Lichtquellen gesetzt, `jam/welt` 69a7811**, 1.277 neue Punkte, Erklärung in `welt-modelle/lichtquellen.md`. Diese Listen nur zusammen mit W3 laden. Das Einlesen übernimmt Bau und Test nach der Gemini-Pause |
| K1: Kernteile an die Quests anschließen | `technik/auftrag-kernteile.md`, Modelle auf `jam/welt` ab ffb8765 | bereit. Anzeige bei Bau und Test zusammen mit W3, Auslöser bei Quests vor I6 |
| S1: Militärstraße und fahrende Trucks | `technik/auftrag-trucks.md`, Wunsch des Users | **läuft** bei 3D-Pflanzen, 3D-Welt und Menüs programmieren |
| W2: Luke, Bulldozer, Uhr mit Glocke, Bodenbruch | W1 | geschrieben, wartet auf den ersten Bau |
| Auftrag 9: Aufzug aus dem Nest | W2 | geschrieben, d70ebf7, gegengelesen, **Korrekturen laufen**. Vorerst ein gemeinsamer Aufzug für alle |
| Auftrag 2b: Leiter am Uhrturm | Korrekturen am Aufzug | geschrieben, fd01566. Danach stellt der Quests-Thread die Uhr wieder nach oben |
| Patience und Reparaturbonus an die Waffen anschließen | Korrekturen an den Quests | danach bei der Programmierung |
| Auftrag 8: Spielen ohne Server, Speichern | Kernkarte läuft | alle neun Punkte der zweiten Prüfung laut Autor behoben, c5c17e1. Nächste Prüfung durch Bau und Tests |
| I4a: Tasche, Ausrüstung, Umbau, Seele, Beute | Entwurf freigegeben | alle elf Punkte der zweiten Prüfung laut Autor behoben, 3680ad6. Nächste Prüfung durch Bau und Tests |
| 3D: Brutmutter | Entwurf bestätigt: `seidenmantis-03.webp`, Hinweise in `concept-art-figuren/entscheidungen.md` | **Fertig gebaut, d4efeef:** durchscheinender Eileib mit 178 Eiern, 257.588 Dreiecke in der Nahstufe, 55 Knochen, 19 Bewegungen, Sturz mit `h8_brood_release` bei 0,400 s. Felsen und Schutzplätze bleiben frei. Offen: Ja des Users zum Aussehen, Kosten der Durchsicht in Unreal, Trümmerbewegung, Kampf im Spiel |
| Zusammenführen, bauen, importieren, packen, Lasttest | Bau-PC frei | **läuft**. Menüs, Quests und neue Commits der Programmierung erst nach den Korrekturen übernehmen |
| Kartenbilder aus der fertigen Welt neu aufnehmen, dazu Galerie und Wendelschacht | Kern in Unreal mit echten Modellen | später, bis dahin gelten die Bilder des Rohbaus |
| Texte auf Deutsch, danach weitere Sprachen | Texte des Kerns haben sich im Spiel bewährt | später. 17 Sprachen, Prüfung durch Menschen nötig |
| Stimmen, Musik, Geräusche | Texte sind fertig. Musik und Stimmen brauchen ein bezahltes Werkzeug | später, Platzhalter reichen |
| Trailer | spielbarer Kern | später |

## Offen

- Spielerzahl je Kartenkopie: erstes Ziel 100, keine feste Grenze. Die Testszene misst es, Stichtag 2027-01-07. Scheitert sie, ist Godot der Rückweg.
- Zielhilfe mit Controller: Main übernimmt den Vorschlag "leicht". Das Fadenkreuz wird über Gegnern nur langsamer, es zielt nie selbst. Abschaltbar.
- Ton: Zwei Sprachfassungen und die Musik teilen sich geplante 40 MB. Nach bisheriger Schätzung braucht die Sprache doppelt rund 6 MB, das passt.
- Landschaft: Sumpfwald mit wenig offenem Wasser, gelbe Schirmbäume, rote Segelblätter, türkise und violette Gewächse, zwei Sonnen in Gelb und Pink. Der Blick vom Dach geht nach Süden über den Sumpf zum toten Baum und zur Stadt Forbearance im Südsüdwesten. Kein Schiffswrack, Safe Arrival erkennt man an drei Anflugringen. Maßgeblich ist `karte/karte.md`.
- Waffenstil, User am 2027-01-01: realistischer und weniger stilisiert, Richtung Helldivers, Tabula Rasa, Warhammer und etwas Gears of War. Nur als Richtung, keine erkennbaren Formen daraus.
- Zehn unterschiedliche Waffenarten, die Waffe aus der Concept Art ist eine davon. [User, 2027-01-01]
- Gegner brauchen viel Nebenbewegung: Maul auf und zu, Zangen, Augen, einzelne Krallen. Körperteile dürfen sich nie durchdringen. Käfer gefallen dem User grundsätzlich.
- **Schleichen kommt ins Spiel**: Hocken mit Strg, vielleicht auch Hinlegen. Ausweichen liegt auf Alt. Tasten in `spieldetails/game-design.md`. [User, 2027-01-01]
- Der User testet künftig auf dem eigenen Linux-Rechner mit Steam und Proton statt auf dem Streaming-PC.
- Der Bulldozer schiebt den Stamm nach Westen von der Straße weg. Seine Lage in `graybox.json` wird dafür getauscht, die Programmierung übernimmt danach die neue Datei.
- Kleine Effekte lassen sich fest in Rüstungsteile einbauen und nicht wieder herausnehmen, zum Beispiel Nachtsicht im Helm oder Sprungfedern gegen Fallschaden in den Stiefeln. Die Geräteplätze bleiben zusätzlich. Jedes Teil kann man groß in 3D ansehen und drehen. [User, 2027-01-01]
- **Grafikqualität:** Modelle auf dem Stand von 2027, viel realistischer und detaillierter als bisher. Nach dem Ja zu den Referenzecken wird auf alles übertragen. [User, 2027-01-01]
- Schießgefühl: am 2027-01-01 vom User angenommen, "ist gut denke ich". Hinlegen wird weggelassen, wenn er nichts anderes sagt. [User, Technik]
- Drohnen: An der Werkbank wählt man einen Bauplan und tauscht passende Teile. Kein freier Baukasten. Jedes Anbauteil bekommt 8 bis 10 deutlich verschiedene Varianten, "es ist momentan viel zu fix und einheitlich". Futuristischer, mit Antrieben, die nicht wie heutige Drohnen aussehen, und bewaffnete Drohnen tragen unsere eigenen Waffen unten am Rumpf. [User]
- Charakter-Editor: Der User will einen richtigen Editor wie in modernen Spielen, männlich und weiblich, Haare, Farben und auch den Körper: größer, kleiner, dicker, dünner, mehr und weniger Muskeln. [User] Größe und Statur ändern nur das Aussehen, nicht Trefferfläche oder Werte. [Vorschlag]
- Ansicht beim Zielen: ohne Visier oder mit eisernem Visier bleibt die Kamera hinter der Schulter, mit jedem richtigen Visier wechselt sie ans Visier. Die Ich-Perspektive bleibt als wählbare Ansicht, wie sie ist, ohne eigene Arme. [User, letzter Satz nach Lesart von Technik]
- Waffenseele wird per Knopf aufgewertet, nicht automatisch. Waffen haben Plätze für Visier, Magazin, Anhänger und Siegel. Rechtsklick zielt durch das Visier. Einzelheiten in `spieldetails/game-design.md`. [User, 2027-01-01]
- Innenhof: Raum gefällt dem User. Licht soll klarer werden, die Ringe der Maschine sollen sich langsam drehen. Beides ist beauftragt.
- Platz: Die Welt braucht nach Schätzung 40 bis 65 MB für Hof, Cult, Nest und Bulldozer, dazu bis zu 20 MB Pflanzen, von Main am 2027-01-01 vorläufig auf 60 MB gepackt für Pflanzen und Wege angehoben. Geplant sind 120 MB. Echte Werte kommen erst mit dem gepackten Spiel. Wird es eng, gilt `technik/platz-sparen.md`: Muster und Töne berechnen statt speichern, nach einem Hinweis des Users.
- Große Welle: Übergabe von Patience startet mit der Ankunft am Schrein, das Signal für die Südmauer erst am inneren Südausgang. So kommt niemand zu spät. Annahme bis zum Spieltest.
- Ankunft: Der User will keinen Krater, sondern einen Militärposten. Annahme von Main: ein altes, verlassenes Landedeck des Cult, auf dem die Kapsel hart aufschlägt. So bleibt die Story gültig.
- Spielzeit: Der Kern muss früh gemessen werden, auch mit jemandem, der ihn nicht kennt. Mitglieder des Jam-Discords dürfen dafür nicht gefragt werden.
- Hosting: Ein Mietserver für etwa 30 Euro im Monat ist vom User für ein bis zwei Monate genehmigt. Bestellt wird erst, wenn er gebraucht wird. Standort und Laufzeit nach dem Jam sind offen.
- Abstand zu Warhammer: Die großen Schulterplatten, der hohe Kragen und der Held ohne Helm auf dem Titelbild erinnern an Space Marines. Beim Abgleich mit den 3D-Modellen Umriss und Schultern deutlicher eigenständig machen.
- Rüstungen: Grundkörper mit einzeln wechselbaren Teilen. **Zwölf Designs, jedes in Leicht, Mittel und Schwer, zusammen 180 Teile, alle frei mischbar und schon in der Demo.** Aufbau, Prüfung und Platz in `spieldetails/ruestungen.md`. [User, 2027-01-01]
- Repo: GitHub gibt 10 GiB LFS-Speicher und 10 GiB Datenverkehr im Monat kostenlos. Nur geprüfte Fassungen einchecken. Kein GitHub-Runner auf privaten Rechnern.
- Animationen: Eine gute Quelle für Gewehr-Animationen fehlt noch. Das Game Animation Sample von Epic trägt den Hinweis "Allows usage with AI: No" und wird ohne Klärung nicht benutzt.
- Was passiert, wenn der Spielserver ausfällt? Das Spiel muss allein spielbar und für die Organisatoren prüfbar bleiben.
- **Regeln am 2027-01-01 geändert**, siehe `docs/rule-changes-2027-01-01.md`: mindestens 15 Minuten Spielzeit, Trailer höchstens 60 Sekunden, spielbar ohne eigenes Konto und ohne Zusatzinstallation.
- **Das Wort "Demo" kommt weder im Spiel noch auf itch.io vor.** Uploads, die als Demo markiert sind, sind vom Jam ausgeschlossen (`docs/rule-changes-2027-01-01.md`). Nach außen ist es ein vollständiges Spiel mit Anfang und Ende, das Ende heißt zum Beispiel "End of chapter one". Intern nennen wir es weiter Demo.
- Endgültige Teilnahmebedingungen sind noch nicht veröffentlicht.
- Gewalt: Die Jam-Seite verbietet Blut nicht ausdrücklich, verlangt aber "suitable for livestreaming". Eine Altersgrenze auf YouTube würde dem Trailer schaden.
- Schwere Waffe "Patience": Main übernimmt den Vorschlag, dass sie mit kleiner Seele startet und durch Abschüsse aufwacht. Der User kann das ändern.
- Name: Der User hat am 2027-01-01 bei TMview nach "Down Comes Heaven" gesucht und nichts gefunden. Das ist keine Rechtsberatung. Vor der Anmeldung im Jam-Portal fehlt noch seine endgültige Bestätigung.
- Slogan: keine Markenprüfung, nur kurze Websuche. "Why wait for Heaven" ist der Titel zweier Lieder.
- Satz für die Spielbeschreibung: nur ein Entwurf, siehe `slogan/ergebnis.md`.
- Technische Leitplanken, vorläufig bis zur Engine-Entscheidung, geplant und nicht gemessen: Gegner einer Familie teilen sich Bildersatz, Skelett und Animationen. Die Welt entsteht aus einem Baukasten. Vertonung und Musik zusammen höchstens 40 MB. Bodenangriffe warnen ab etwa einer Sekunde vorher. Der ganze Beitrag muss in 512 MiB passen.
- Nicht benutzen, Lizenz schließt die EU aus: MiniMax H3 mit eigenen Modelldateien, Hunyuan3D 2.1.
- Trailer: Propagandaspots zuerst aus eigenen Plakaten in bewegten Ebenen testen.
- Bildmodell: GPT Image 2.6 Sunburst, fest eingestellt, damit der Stil gleich bleibt. Bis zu fünf Referenzbilder möglich. Ein Bild hat höchstens etwa 1,57 Millionen Pixel, für 4K muss vergrößert oder nachgezeichnet werden. 

## Später: Werkzeuge mit Kosten

Vorgabe des Users: erst mit einfachen Mitteln möglichst weit kommen. Main fragt erst, wenn es ohne eine Lizenz wirklich nicht weitergeht, dann mit Grund und Preis. Gekauft wird nur nach seiner Freigabe.

| To-do | Auslöser | Bis dahin |
| --- | --- | --- |
| Suno, bezahlter Plan | Militärsong und weitere Songs werden gebaut. Der User rechnet fest damit | Eigene oder frei lizenzierte Platzhalter. Keine Gratis-Songs von Suno, die sind nur privat erlaubt |
| Videomodell | Landung oder Marsch im Trailer gehen mit Plakaten und Spielaufnahmen nicht gut genug | Plakate in bewegten Ebenen, Aufnahmen aus dem Spiel |
| 3D-Generator (Tripo oder Meshy) | Engine steht fest und einfache Wege reichen nicht | Blender mit Agent, einfache Modelle |
| Stimmen | Texte der Hauptgeschichte sind fertig | Untertitel |
| Direkter OpenAI-Zugang | Bilder sind auch nach dem Vergrößern zu klein | vorhandener Zugang |
