# Status Main

Stand 2027-01-01 18:13 UTC, Start der spielbezogenen Arbeit: 06:00 UTC.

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
| Interface-Design | `interface/` | Kampfbildschirm und Menüs bestätigt. Figur und Tasche gefallen dem User zum Großteil: Tasche als Raster wie in Tarkov mit Boxen zum Sortieren. Jetzt Waffen aufwerten, jedes Teil groß in 3D ansehen, fest eingebaute Extras in der Rüstung |
| Story und Quests | `story/` | **Fertig**, vom User freigegeben: neun Hauptquests, neuer Pflichtteil H2b, 50 Nebenquests, 6 wiederholbare Aufträge, 8 Ereignisse. Gebaut werden zuerst nur die Hauptquests des Kerns und H2b |
| Concept Art: Figuren und Gegner | `concept-art-figuren/` | Rüstungssets 1 bis 10 gefallen dem User. An 11 und 12 wird mit ihm gearbeitet: Schultern auf die Hälfte, übrige Rüstung auffälliger. Wiederbelebungsstab für den Hirten noch offen. Danach Brutmutter und Tender Ovid |
| Concept Art: Titel und Logo | `concept-art-titel/` | **Vorläufig fertig**, vom User bestätigt. Titelbild `relikt-dch.webp`, Schriftzug `titel-marken.png`, Spielsymbol `zeichen-11.png`, Abzeichen `clemency-4.webp`. Reinzeichnung nach den 3D-Modellen |
| Wissen zu Bild- und Videogeneratoren | nur lokal | **Fertig**, Leitfaden an Concept Art gegeben |
| 3D-Pflanzen | `pflanzen/` auf Branch `jam/pflanzen` | Alle 25 Arten, Schwebewesen mit Video und toter Baum als Wahrzeichen, Commit e2bfe0d. 102 weitere Formen in der Schlussprüfung. Danach Platzierung für den Kern, dann Pause bis zum Importtest |
| Technik und Engine | `technik/` auf Branch `jam/technik` | Hocken, Liegen und Schleichen laufen im Selbsttest, Commit 8103070. Packt gerade die Testfassung des Schießraums für den User |
| 3D-Modelle | `modelle/` auf Branch `jam/modelle` | Zweite, wuchtige Fassung von Spare, Commit 530fb8c, liegt beim User. Ebenso zehn Waffenentwürfe. Drei bewegliche Käfer fertig. Jetzt wird Spare in Grundkörper und fünf Rüstungsteile zerlegt |
| 3D-Welt | `welt-modelle/` auf Branch `jam/welt` | Soft Landing, Post Relief von außen mit Nordtor und Uhrturm, Innenhof in drei Zuständen, Nest, Bulldozer, Commit d5f64c0. Jetzt Halle des Porters bis zum Schacht, danach Boden und Alterung innerhalb der Mauer |
| Unreal-Funktionen nutzen | `technik/unreal-funktionen.md`, `technik/unreal-anleitungen.md` | fertig: Entscheidung je Funktion, Lizenzen, elf Aufträge U1 bis U11, Anleitungen aus 37 Videos |
| Programmierung | Branch `jam/spiel` | Die ganze Kernkarte läuft, alle 8 Tests bestanden (4849881). Lasttest, Importwerkzeug und Schleichen zusammengeführt, Commit 8a0bc07, **nicht kompiliert**. Jetzt das Kampf-Interface "Linie" |

## Nächste Schritte

Main geht diese Liste nach jeder Übergabe und bei jeder Kontrolle durch.

| Schritt | Voraussetzung | Stand |
| --- | --- | --- |
| 3D: Grundkörper und Spares Startrüstung in fünf Teilen | zweite Fassung von Spare fertig | **läuft**. Gemeinsame Oberflächen für alle Sets, sonst reicht der Platz nicht |
| 3D: zweites Rüstungsset als Beweis für den Wechsel, danach zehn weitere | Grundkörper, Entwürfe in `concept-art-figuren/sets-01.webp` und `sets-11-12.webp` | Set 03 als Beweis, danach die übrigen |
| U1 bis U3: Waffengriff, Oberflächen, Rüstungswechsel | Importtest 6a, Spare mit Grundkörper und zwei Sets | Für U1 liegen die Griffpunkte bereit: `Spare.json` und `Rifle.json` auf `jam/modelle`, Commit ff57276, Anleitung in `modelle/stand.md`. Wartet auf Bau-PC, danach Neon |
| U4: MetaHuman-Kopf testen, zuerst Garrity | U3. Rohdaten der Köpfe nie ins öffentliche Repo und nie an Bildmodelle | wartet |
| Bewegungen für Spare und NPCs | Generator in Unreal 5.9 (NVIDIA Kimodo, experimentell). Zugang bei Hugging Face zu Meta-Llama-3-8B-Instruct, Bau-PC frei | Lizenz laut Recherche in Ordnung, 12 GB Grafikspeicher reichen voraussichtlich. Wartet auf den Zugang durch den User und auf den Bau-PC. Waffengriff, Nachladen, Treffer und Sterben entstehen in Control Rig |
| Läufer, Spucker und Porter in Unreal importieren | Auftrag 6a, Stand fce1c47, 51 Knochen | Skript in Arbeit, wartet auf den Bau-PC |
| 3D: Spare und Trupp | Einzelansichten nach `trupp-06.png` | danach, Ansichten macht der 3D-Thread |
| 3D: The Porter und Spucker, zweite Fassung | erste Fassung gebaut | nach den Rüstungen. Porter braucht wuchtigere Beine, geschichtete Platten und ein richtiges Gesicht wie auf der Vorlage |
| 3D: Hirte und Schütze | Entwurf des Hirten | Annahme von Main: Im Kern zuerst das Krötenvolk, der Schütze steht in `volk-waffen-01.webp`. Kommt nach The Porter |
| 3D: Baukasten für Landedeck, Post Relief und Nest | Bilder bestätigt, Maße aus `raeume.md` | **läuft** |
| Gespeicherte Karte `TheLenience` anlegen, Räume weiter aus der Textdatei laden | Aufträge 2 und 3 laufen | vor U6, danach Neon. Abgrenzung in `technik/auftraege.md` |
| U6 und U7: Wald mit PCG, Wind, Durchlaufen, Schwebewesen | graue Räume laufen, Pflanzen in Endqualität, Vorgaben in `concept-art-welt/3d/arten/bewegung.md` | wartet auf den Bau-PC |
| U5, U8 bis U11: Käferfüße, Licht, Ton, Masse, Editorhilfe | siehe `technik/unreal-funktionen.md` | danach |
| 3D: Bulldozer und Baumsturz | keine Bildvorlage nötig | beide gebaut, die Szene entsteht in Unreal mit den Aufträgen zur lebendigen Welt |
| 3D: Pflanzenbaukasten | alle 25 Arten gebaut | **läuft**: auf rund 80 Baumformen und 60 kleinere erweitern. Roh 19,6 MB, notfalls fallen 8,1 MB doppelte Fertigmodelle weg |
| Aufträge 1, 2, 3, 5, 6a: Packen, graue Räume, Laufwege, Lasttest, Importtest | Engine gebaut, Bau-PC frei | Alles geschrieben, 2 und 3 laufen. Offen auf dem Bau-PC: Packlauf, 300 wache Gegner, Importtest, Lasttest. Der PC gehört gerade der Technik |
| Pflanzen in Unreal vergleichen: fertiges Modell gegen Bausteinliste | Auftrag 6a, Testpaket auf `jam/pflanzen`, Commit aba64b1 | wartet auf den Bau-PC |
| Schießraum spielen | Schleichen eingebaut, Windows-Fassung gepackt, läuft mit Proton | Technik arbeitet daran, danach ist der User dran |
| Gegnerverhalten und Waffen, Aufträge 4 und 6 | Schießraum gefällt dem User | wartet auf den Schießraum |
| Lebendige Welt: Bulldozer, Arbeitsszenen, Patrouillen | Räume und Schießen stimmen, KI-Begleiter für Patrouillen | geplant in `spieldetails/lebendige-welt.md` |
| Interface in Unreal: "Linie", danach Karte mit Minimap (Auftrag I2), Tasche und Figur, Hauptmenü | Entwürfe bestätigt, Engine gebaut | **"Linie" läuft** bei der Programmierung, I2 folgt direkt danach. Tasche und Figur nach dem Ende der Runde mit dem User |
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
- Innenhof: Raum gefällt dem User. Licht soll klarer werden, die Ringe der Maschine sollen sich langsam drehen. Beides ist beauftragt.
- Platz: Die Welt braucht nach Schätzung 40 bis 65 MB für Hof, Cult, Nest und Bulldozer, dazu bis zu 20 MB Pflanzen. Geplant sind 120 MB. Echte Werte kommen erst mit dem gepackten Spiel.
- Große Welle: Übergabe von Patience startet mit der Ankunft am Schrein, das Signal für die Südmauer erst am inneren Südausgang. So kommt niemand zu spät. Annahme bis zum Spieltest.
- Ankunft: Der User will keinen Krater, sondern einen Militärposten. Annahme von Main: ein altes, verlassenes Landedeck des Cult, auf dem die Kapsel hart aufschlägt. So bleibt die Story gültig.
- Spielzeit: Der Kern muss früh gemessen werden, auch mit jemandem, der ihn nicht kennt. Mitglieder des Jam-Discords dürfen dafür nicht gefragt werden.
- Hosting: Ein Mietserver für etwa 30 Euro im Monat ist vom User für ein bis zwei Monate genehmigt. Bestellt wird erst, wenn er gebraucht wird. Standort und Laufzeit nach dem Jam sind offen.
- Abstand zu Warhammer: Die großen Schulterplatten, der hohe Kragen und der Held ohne Helm auf dem Titelbild erinnern an Space Marines. Beim Abgleich mit den 3D-Modellen Umriss und Schultern deutlicher eigenständig machen.
- Rüstungen: Grundkörper mit einzeln wechselbaren Teilen, zwölf eigenständige Sets **schon in der Demo**, zwei davon extrem extravagant wie in Classic WoW, nicht alle in Weiß und Rot. Aufbau in `spieldetails/ruestungen.md`. Ideen in `trupp-04.png`. Die geplanten 35 MB für Spieler, Waffen und Begleiter reichen dafür voraussichtlich nicht, gemessen wird am ersten Set.
- Repo: GitHub gibt 10 GiB LFS-Speicher und 10 GiB Datenverkehr im Monat kostenlos. Nur geprüfte Fassungen einchecken. Kein GitHub-Runner auf privaten Rechnern.
- Animationen: Eine gute Quelle für Gewehr-Animationen fehlt noch. Das Game Animation Sample von Epic trägt den Hinweis "Allows usage with AI: No" und wird ohne Klärung nicht benutzt.
- Was passiert, wenn der Spielserver ausfällt? Das Spiel muss allein spielbar und für die Organisatoren prüfbar bleiben.
- **Regeln am 2027-01-01 geändert**, siehe `docs/rule-changes-2027-01-01.md`: mindestens 15 Minuten Spielzeit, Trailer höchstens 60 Sekunden, spielbar ohne eigenes Konto und ohne Zusatzinstallation.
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
