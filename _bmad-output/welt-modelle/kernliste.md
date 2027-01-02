# Spielkern · sichtbare Welt

[Die 20 größten Dateien und mögliche Einsparungen nach der Paketmessung](groesste-dateien.md)

## Nachtrag zum Bestand

- [Rundgang vom Absturz bis zum Dach](rundgang.md) mit fünf Bildbefunden. Gang, Aufzug, Lampenraum, Dachrampe und Licht am Esstisch sind überarbeitet. Welt gesamt 136.950.577 Bytes vor dem Packen.

- [Nest in dritter Fassung](nest.md) mit geprüften Griffstellen, eigenen Borkenkarten und Licht an Eiern, Harz und Ring. Die Werkbank hat eine zweite Lampe und die Risse am Dachweg sind tiefer. Welt gesamt 133.513.632 Bytes vor dem Packen.

- [Fahrzeug mit getrennten Rädern](kern-einbau.md) ersetzt die starren Trucks aus outlook und props. Welt gesamt 132.733.691 Bytes vor dem Packen.

- [Werkstatt, Sanität, Schalen und Ferne](kern-einbau.md) ergänzen den Hof und das Nest. Die unbegehbare Kulisse reicht bis zur gebrochenen Brücke. 1.457.797 Bytes in props, Welt gesamt 133.148.816 Bytes vor dem Packen. Rauch und Bewegung der Lichtspuren bleiben beim Spiel.

- [Ringbruch bei H8](kern-einbau.md) ergänzt das Nest um vier ablösbare Bögen mit zwölf Fallbahnen, Wandresten und Trümmern. Mit der Brutmutter aus d4efeef1 geprüft. 401.497 Bytes in ringfall, Welt gesamt 131.691.019 Bytes vor dem Packen.

- [Zweiter Durchgang von Werkstatt bis Dach](kern-einbau.md) ersetzt passage. 3.110.601 Bytes für den Satz, 131.289.522 Bytes für die ungepackte Welt.

- [Sonnen und Nebel](kern-einbau.md) sind über horizon/sun.json und den einmaligen Verweis auf plants/hain/Nebel.json verfügbar. Welt gesamt 130.694.321 Bytes vor dem Packen.

- [Fertiger Hof und Planet](kern-einbau.md) ergänzen H1 und H9. Waffen und Flugbewegung bleiben extern. 2.510.396 Bytes für outlook, Welt gesamt 130.693.453 Bytes vor dem Packen.

- [Wege durch die Ruine und das Nest](kern-einbau.md) decken die alten Abschnitte von H2, H8 und H9 samt Aufzug, Wandbild und Nischen ab. Die Schrotflinte, die Gegner und die Bewegung im Spiel bleiben extern. 2.515.400 Bytes für passage, Welt gesamt 128.183.057 Bytes vor dem Packen.

- [Nahfassung der Übergabe](kern-einbau.md) ersetzt die erste Fassung von altar. Der Schrein steht jetzt seitlich der Stütze. 597.137 Bytes mit Listen, Welt gesamt 125.110.045 Bytes vor dem Packen.

- [Nahfassung der Reparaturen](kern-einbau.md) ersetzt die erste Fassung im selben Ordner service. Neu 2.799.958 Bytes einschließlich beider Karten. Welt gesamt 124.855.619 Bytes vor dem Packen.

- [Schrein und Übergabe](kern-einbau.md) sind in altar/szene.json vorhanden. Früher Schrein mit 29 Einzellichtern, Halter, Siegel, Opfergaben und Ablage. Das Hofhorn kommt aus service. Fünf neue FBX, Paket 342.711 Bytes, Welt gesamt 123.171.867 Bytes. Waffen bleiben extern.

- [Reparaturen und Vorräte](kern-einbau.md) sind in service/szene.json vorhanden. Das umfasst H1 Handfunk, H2b Geschütze samt drei Teilen, Uhrfeder oben, drei Lautsprecher und H7 bis H8 Munition, Verbände und Kisten. 18 FBX, 1.116.206 Bytes mit Listen, Welt gesamt 122.829.156 Bytes. Die frühere Bestandsaufnahme folgt unten.

## Ausgangsstand

Bestandsaufnahme vor den Ergänzungen auf jam/welt 26f69627. Grundlage sind auf main 6e10e6ed die Hauptquests einschließlich Regie und stiller Hinweise, Räume, Spielkern und die vier Kernabschnitte der Teileliste. Abgleich mit den acht Aufgaben in game/Content/Data/quests.json auf jam/quests 345eb21d. Die Zeilenbereiche schließen beide Enden ein. **Vorhanden** bezeichnet ausgelieferte Modelle und Aufstellungen. **Alt** bezeichnet graue oder frühere Formen. **Fehlt** gilt auch für fehlende Zustände vorhandener Teile. **Extern** nennt die Zuständigkeit. Spielablauf, Effekte, Ton und Anzeige brauchen jeweils die Anbindung im Spiel.

Dateien relativ zu [art-source/export/world](../../art-source/export/world/). Ein Name wie Landing_Feder steht für landing/SM_Landing_Feder.fbx. Hoch liegt in hochkultur. Die zugehörigen Listen sind [Ankunft](../../art-source/export/world/landing/szene.json), [Mauer](../../art-source/export/world/bastion/szene.json), [Abstieg](../../art-source/export/world/descent/szene.json), [Ruine](../../art-source/export/world/zustaende/ruine.json), [Vorposten](../../art-source/export/world/zustaende/vorposten.json), [fertiger Hof](../../art-source/export/world/zustaende/fertig.json), [Nest](../../art-source/export/world/brut/hoehle.json), [Dach](../../art-source/export/world/horizon/ende.json) und [graue Kollision](../../art-source/export/world/graybox/graybox.json). Orte in Metern Ost, Nord, Höhe. Nord wird im Spiel zu negativem Y.

## H1 · Aufschlag

| Zeilen | Bestand und sichtbarer Wechsel |
| --- | --- |
| 01–04 | Vorhanden Landing_Kapsel mit Innenring Ø 9 × 10 und Landing_Rauchfass. Extern Trupp, Ovid, Gesang und Weihrauchpartikel. |
| 05–09 | Vorhanden drei Landing_Halter. Extern Waffenmodelle Scharfschützengewehr, Sturmgewehr, Maschinenpistole, Wahl und leerer Halter nach Entnahme. |
| 10–14 | Fehlt Planet mit wiedererkennbarer Küste. Vorhanden abfallende Landing_Luke mit 39 Schlüsseln in hatch. Extern Abwurf, Aufschlag, erstes Monster und Truppbewegung. |
| 15–21 | Vorhanden Deck und Weg zum Nordtor, Vorplatz und Deckung. Extern Garrity, Tully, Wick, Dunmore, Calder, Spare, Läufer, Kampf und Zählung. |
| 22–23 | Vorhanden Bastion_Schrift ORISUNE, Bastion_Zeichen auf der Schrift und Bastion_Bolzen separat, vorher verborgen. |
| 24–26 | Fehlt tragbares Funkgerät. Vorhanden Quartier_Funk als spätere Station. Extern Rauschen und Antwort. |

- Vorhanden Landing_Deck, Gitter, Delle und Flicken zusammen 180 Felder, 14 Schutzwände einschließlich 07 und 09, 28 Cult_Gelenkfuss, vier Unterstände, zwei Masten mit Doppelkopf, 20 Bodenlichter, 19 Bleche, 17 Straßenfelder, 34 Rinnen, 18 Cult_Kiste, zehn Quartier_Fass, zwölf Cult_Kabel. A1 in raeumer/raeumer.json mit Rahmen, Laufwerken, Ketten, Kabine, Armen, Schild, Motor und Gebet, Schubweg in a1PushCm.
- Vorhanden Landing_Ufer, Wasser, Grubenrand, Geroell, Brut_Deckungsfels. Extern Pflanzenpaket mit Gliederstamm, Wurzelteller, Ästen, Schirmbäumen, Segeln, Rosetten, Blasenbüschen, Moos, Ranken, Ried, Schieferbruch und Kriechwurzeln. Beim Geländeeinbau ersetzt terrain/Fork die alte Zufahrt am Abzweig.

## H2 · Untere Ebene

| Zeilen | Bestand und sichtbarer Wechsel |
| --- | --- |
| 01–02 | Vorhanden hohe Eingangshalle mit Dachloch, Landing_Schale, Band, Spitze, Bruchspitze, Hoch_Boden, Laub und Geröll. Extern Wurzeln und Gegner. |
| 03–04 | Alt raum2_licht, raum3_gang, raum4a_aufgang, raum4b_durchgang. Fehlen fertige Wände, Boden, Decken, Podest mit kabelloser Lampe, Ausbruchwände in vier Nischen intakt und offen, Fremdabfall, Waffenschrank geschlossen und offen. Extern Schrotflinte, Spucker und Läufer. |
| 05–07 | Vorhanden Hof, Descent_Hallenbogen, Torbogen, Deckenkranz, vier Rammstuetze, Schrammen und Bodenplatte. Extern Hirte, Porter mit eingewachsenem Tor und Tod. |
| 08–13 | Vorhanden Hoch_Tuer letzte Tür, Rückweg und Abkürzung, Descent_Bett ×9, Gesuche ×3 mit 378 Blättern, Briefstapel, Spind, Matratze, Stiefel und Feuchte. Quartier_Waesche, Vorhang, Koffer, Buendel, Bettrolle, Esstisch, Kerzen, Cult_Bank und Lager_Feldlicht. Extern neun Besatzungsmitglieder, Hobday, Ovid und Dialog. |
| 14–16 | Extern Lowe mit großer Uniform und Namensschild. Vorhanden Hofzustände, Sperren Ost und Süd als Hoch_Tuer. Die Türmodelle stehen auch in vorposten und fertig. Öffnung mit Kollision synchronisieren. |

Hoch_Bogenwand, Wand, Schale, Sturz, SturzOben, Dachschale, Gewoelbe, Rippe, Lichtrippe, Leuchte, Torhaelfte, Galerie mit Brüstung, GalerieOffen, Absatz, Treppe, Absturz, Bruch, Bruchboden und Harz sind vorhanden. Hoch_Spindel ab +4,6 mit je 14 Ring und RingAussen, Bewegung in motion. Alt geheime Galerienische bei 285°, +6. Fehlen kleiner gepflegter fremder Schrein und Munitionsfach.

## H2b · drei unabhängige Reparaturen

| Zeilen | Bestand und sichtbarer Wechsel |
| --- | --- |
| 01–02 | Fehlen Verschluss (−23,44), Zuleitung (23,33), Zielkopf (55,37), jeweils Fund, weg und montiert. Alt Ostsockel (61,7,1,2) bis H9. Cult_Geschuetzsockel im Hof und später Ost und Süd vorhanden. Fehlen drehbare Aufbauten, defekter und reparierter Zustand mit Lampe und frischem Siegel. Extern Verteidigung, Zielwahl und Schüsse. |
| 03 | Vorhanden Landing_Werkzeugkasten, Oelkanne und herausnehmbare Feder bei A1. Bastion_Turm ×17, Leiter ×14 an der Westseite, Umgang +56, vier Cult_Zifferblatt mit Minute und Stunde bei 04:10 auf +63, Uhrlicht aus und an, Bastion_Glocke und beweglicher Kloeppel für 1–3 Schläge. Fehlt Federaufnahme leer und bestückt. Die Aufgabe benutzt unten (31,6,12), der Plan verlangt den Aufstieg. Beide Orte vorsehen. |
| 04 | Alt Cult_Horn Nord (−46,87), Süd (−7,−65) und erst in fertig am Schrein (14,−14). Fehlen je Defekt, Reparatur, Schalter, Fahnenpaar und bewegliches Lampenlicht. Die drei übrigen Hörner im Endhof sind Kulisse. |
| 05–06 | Vorhanden Bastion_Mauer, Fluegel, Tragwerk, Deckung, Wellblech, Flicken, Fahrspur, Laufspur, Pfuetze, Gras, Cult_Panzerplatte, Geruest, Gelenkfuss, Kabel, Energieblock, Lager_Feldlicht. Fehlen A2 Schweißgerät, zwei Masken, Schlauch und Reparaturblech. Extern Dämmerung, Stille und Alarm. |

## H7 · Verteidigung und Übergabe

| Zeilen | Bestand und sichtbarer Wechsel |
| --- | --- |
| 01–06 | Vorhanden Torflügel Nord, Ost und Süd, Fronten, Stellungen, Südbresche und Deckungen. Extern Öffnung nach Alarm, Schläge, Gegnerwellen und Funk. |
| 07–09 | Vorhanden Cult_Schrein, Kerzenbrett und Quartier_Kerzen erst in fertig. Fehlen Schrein im Vorposten, Wiege voll und leer, Opfergaben, Siegel und Anzeige. Extern Patience, Salve und Musik. |
| 10–14 | Fehlt Ablage an Steinen (−13,−57) für Calders angelehntes und abgeholtes Gewehr. Extern Tod außer Sicht, Gewehr und Verstummen. Kein Körper an der Ablage. |
| 15–20 | Fehlt loses, dann aufgeklebtes Siegel. Extern Ovid, Lowe, Waffenübergabe und sieben, danach acht Kerben im Kolben. |
| 21–27 | Extern Aufstellung, Zählung, Funkspruch und Rauschen. Handfunk wie H1. |

Durchgehend fehlen aufhebbare Munition und Verbände sowie offene und geschlossene Nachschubkisten. Extern Beuteverteilung, Pistole, Seelenaufstieg und alle getragenen Waffen.

## H8 · Nest

| Zeilen | Bestand und sichtbarer Wechsel |
| --- | --- |
| 01–04 | Vorhanden Bodenplatte heil, Bruchrand, Bruchlippe, Bruchsteg nach Einsturz, Rampe −6, zwei Hoch_Tuer und Descent_Schleusenrippe, Pfeilerblende. Extern Begleiter oder Funk. |
| 05–06 | Vorhanden Descent_Schacht ×54 bis −26, Brut_Wurzelbogen, Wandwulst, Harzfaeden, Brutbelag und Blasen. |
| 07–08 | Alt 28 m Gang. Fehlen glatte Felder, Wandbild 12 × 4,2 mit Anflugküste, getrennte Schrift ORISUNE und Nachschub. Vorhanden Brut_Durchlass zur Höhle. |
| 09–10 | Vorhanden Brut_Hoehlenwand, Gewoelberippe, Deckenkappe, Nestgalerie, Ringbruch, Nestboden mit Rillen, Bruchsaum, vier Eigruppe und drei einzelne Ei. Extern Pulsieren, Zerstörung, Brutmutter an der Decke. Fehlen lose Schalen nach Zerstörung. |
| 11–15 | Vorhanden drei Brut_Deckungsfels zum Schutz beim Schrei, Nische und Eier. Extern Schrei im Kern, Ansturm, Feststecken und Verteidigung der Eier erst mit späteren Phasen. |
| 16–18 | Extern tödlicher Sturz nach Phase eins. Vorhanden letzte drei Eier entfernbar. Alt Aufzug 6 × 6 mit zwei beweglichen Blättern, Sperre unten und Fahrweg, Hoch_Tuer oben vorhanden. Fehlen Kabine, untere Sperre, beide Blätter und Bedienung in Endqualität. |

Vorhanden Brut_Haut, Blattpilz, Strang1 bis Strang6 und Befall. Fehlen Panzertier als Bodenmotiv, blaugrünes Polster und violette Faserbüschel in der Höhle.

## H9 · Meldung und freier Rückweg

| Zeilen | Bestand und sichtbarer Wechsel |
| --- | --- |
| 01–02 | Vorhanden fertiger Hof mit Küche, Sanität, Werkstatt, Funk und Kartentisch. Fehlen zwei Trucks mit sechs Rädern, Plane, Ladefläche und Scheinwerfern, neun Gewehrplätze und Siegel. Extern besetzte Mauern, Wick und Ovid mit Patience. |
| 03–06 | Vorhanden Hoch_Tuer auf +6, Landing_BrustBase, BrustSalt, BrustRust und vier BrustBeacon auf +24. Alt zwei Rampen, Umgänge und Dachpodest 12 × 6. Fehlt Gesuch oben auf Garritys Tisch. |
| 07–10 | Vorhanden Quartier_Funk auf Galerie und Lager_Karte auf Cult_Kartentisch. Fehlt Handfunk für Antwort. Extern Meldung über 412 Posten. |
| 11–12 | Vorhanden Horizon_Ridge, Forbearance mit Einzelfenster, DeepKindness mit Glut und SafeArrival mit drei Ringen. Nacheinander sichtbar und danach eingeschaltet lassen. |
| 13–14 | Extern Ruf, Musik, Titel und Rückkehr ins Spiel. |
| R-01–06 | Extern Aufhelfen, Blut, Lebensanzeige, beide Waffenaufstiege und Funk. Kein zusätzlicher Kulissenzustand. |

- Vorhanden Quartier_Aggregat, Netz, Kran, Fass, Sack, Depot, Vorrat, Kessel, Esstisch mit Geschirr, Schubkarre und Funk mit Antenne, Cult_Plane, Kiste und Bank, Lager_Leitungen, Werkbank, Feldherd, Feldlicht, Trage und Spur. Fehlen Ergänzungen für Werkzeugbrett, Ausgabetische, Verbandskästen, Sichtschutz, Antennen, Weglichter und Bestückung nach Teileliste. Die Stückzahlen sind Richtwerte, freie Wege haben Vorrang.
- Vorhanden terrain/Ground, Fork, Foothills und Water mit See und Wasserarmen. Extern Wald, Fernpflanzen und Totholz aus dem Pflanzenpaket. Fehlen Absperrungen mit Schild, Ferntrucks, Lichtspuren, ferner Fluss, Schluchtrand und Steilwand, Pfeiler, abgerissene Fahrbahnen und Rauch. Zwei Sonnen und Nebel bisher nur als Probe in art-source/world/reference/roof.py. Fehlt die Spielaufstellung.
