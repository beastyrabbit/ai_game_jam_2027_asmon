# Qualität der Modelle: Realismus

Vorgabe des Users vom 2. Januar 2027, wörtlich: "viele der modelle 1. haben keine custo maerialien für alles und sehen deshlab absolut billig aus. und numemr zwei sind nicht high poly also nciht von hoher qualität das muss viel besser werden. wir brauchen ja schon realismus. wir orientierun uns an helldivers"

Helldivers ist der Maßstab für Realismus, Material und Abnutzung. Keine Form, kein Zeichen und keine Rüstung daraus nachbauen.

**Diese Vorgabe geht vor allen früheren Größengrenzen einzelner Modelle und vor "keine neuen Bilder".** Diese Grenzen kamen von Main und haben die Qualität gedrückt.

## So kommt es ohne Zutun des Users zustande

Der User am 2. Januar: "Es kommt mir irgendwie so vor, als müsste ich jeden Blödsinn korrigieren, obwohl es überhaupt nicht notwendig sein sollte". Und zu den Figuren: "Wir wollen alle Qualität haben. Wir wollen richtig geile Charaktere haben. Wir wollen richtig geilen Stoff haben und wir wollen richtig geile Haut haben". Maßstab ist Helldivers 2.

Der Grund lag bei Main: Diese Datei lag nur auf `main` und fehlte auf allen 3D-Branches. Deshalb gilt jetzt:

1. Der Kern steht in `AGENTS.md`. Jeder 3D-Branch übernimmt ihn. Jeder neue Auftrag verweist darauf.
2. Jede Lieferung enthält eine kurze Tabelle: je Werkstoff und Körperteil, was die Vorlagen zeigen, was unser Modell zeigt, was noch fehlt.
3. **Main prüft zuerst und gibt Schwaches zurück.** Der User bekommt nur Stände, die diesen Vergleich bestehen, oder einen ehrlichen Hinweis, was noch nicht stimmt.
4. Nennt der User in einem Thread einen Mangel, der auch andere betrifft, trägt Main ihn hier ein und gibt ihn sofort an alle 3D-Threads.

## Was bisher falsch lief

Gemessen am 2. Januar in den Exporten:

- **Karten viel zu klein.** Von 143 Karten auf `jam/modelle` haben nur 4 die Größe 2048, die meisten 64 bis 256 Pixel. Bei Gegnern und Drohnen ist es genauso.
- **Oberflächen geteilt.** Viele Modelle benutzen dieselben kleinen Kacheln, nur anders eingefärbt. Stoff, Haut, Leder und Metall wirken dadurch alle wie Plastik.
- **UVs verloren.** Beim Zusammenbauen der Pflanzen gingen die UVs der Einzelteile verloren, alle trugen dasselbe Muster. Behoben in `jam/pflanzen` 7236744. Jeder Export wird deshalb zurückgelesen und darauf geprüft, dass jedes Teil eigene, unverzerrte UVs und jeder Materialplatz eigene Karten hat.
- **Form zu grob.** Ovid hat rund 51.000 Dreiecke, die ganze Rüstung von Spare rund 29.000. Falten, Nähte, Kanten und Schrauben fehlen oder sind nur aufgemalt.

## Urteil des Users zum Läufer 03, 2. Januar 2027

Keine Freigabe. Wörtlich: "Insgesamt nicht schlecht." "wir sind so bei vielleicht 60% von dem, was ich nachher als reales Modell brauche." Man sehe "an vielen Stellen", "dass es mehr oder minder eine Ebene ist, mit gefakten Linien aufgezeichnet. Dieser 3D-Effekt des Models ist noch nicht wirklich gut." "diese tiefen Risse zum Beispiel müssen im Modell drin sein". Moos soll "dynamisch" sein, "jedes Mal irgendwie ein bisschen anders" oder "manchmal auch gar nicht". Gegen die Monster in Helldivers fallen unsere noch deutlich ab.

Daraus folgt für **alle** Modelle:

- **Tiefe ist Form.** Tiefe Risse, Kanten, Abplatzer und Fugen stehen im Spielmodell. Feine Risse kommen gebacken aus dem Hochmodell. Nichts davon wird als Linie oder Schatten in die Farbe gemalt.
- **Zuerst das Graubild ohne Normalenkarte prüfen.** Wirkt das Modell dort flach, ist es nicht fertig.
- **Gewachsene Oberflächen kommen aus echten Scans**, nicht aus Zufallsrauschen. Höhenkarten und gescannte Modelle unter CC0 werden in das Hochmodell verschoben, in großer, mittlerer und feiner Größe. Beim Straßenrand kam der Sprung dadurch. Läufer 04 ohne Scans hat mehr Form, wirkt nah aber wie zerknülltes Papier. [Main]
- **Kein Tier gleicht dem anderen.** Moos, Schmutz, Farbe und fehlende Plattenstücke wechseln je Tier über einen Startwert, auf allen Clients gleich.
- Die Dreieckszahlen unten sind Richtwerte. Beim Läufer sind für das Muster bis 250.000 in der Nahstufe erlaubt. [Main]

## Urteile des Users zu Straßenrand und Ovid, 2. Januar 2027

**Straßenrand, vierte Fassung: "das ist für den Moment in Ordnung".** Die Mischauflösung ist bestätigt, er sieht keinen Unterschied zu den großen Karten. Der Weg dorthin war seine Anweisung: "Guck dir doch Originalbilder an. Geh auf Google und hol dir 20 Bilder davon". Und: "benutz bitte auch diese Ideen, dass du dir Vorlagen holst und mit diesen Vorlagen arbeitest, [...] für alle anderen Themen auch".

**Ovid:** Der Stoff sieht "deutlich besser aus". Offen sind das Stoffmaterial und das Verhalten in Bewegung. Hand und Gegenstände am Gürtel waren nicht gut, die Hand "absolut beschissen". Körper, Hände und Gürteltasche werden gerade neu gebaut.

Daraus folgt für **alle** Modelle:

- **Zuerst echte Vorlagen.** Vor jedem Modell mindestens 20 Fotos des echten Gegenstands oder Tiers ansehen und aufschreiben, wie er gebaut ist, wie er altert und wie er liegt. Nur ansehen, keine fremden Bilder speichern, hochladen oder nachzeichnen.
- **Unsicher? Erst lernen, dann bauen.** Zu fast allem gibt es ein YouTube-Video oder eine Anleitung. Browser und Ardia sind dafür vom User dauerhaft freigegeben, ohne Nachfrage. Was man daraus übernimmt, steht in zwei Sätzen im Bericht. [User, 2. Januar 2027]
- **Es muss Sinn ergeben.** Jedes Ding hat einen Zweck, steht dort, wo man es hinstellen würde, und sein Schaden passt zu seinem Alter. Nichts schwebt, alles ist befestigt oder liegt auf.
- **Kein falscher Glanz.** Rinde, Beton, Stoff und Erde sind matt. Mehrfach vom User bemängelt.
- **Eigene Mängel vor dem Zeigen beheben.** Der User will nicht jedes Mal wiederholen, dass die Qualität hoch sein muss.

## Der neue Weg für jedes wichtige Modell

1. **Hochauflösendes Modell zuerst**, mit mehreren Millionen Dreiecken: echte Falten mit Gewicht, Nähte, Materialdicke, gefaste Kanten, Schrauben, Dellen, Poren, Sehnen.
2. **Spielmodell daraus ableiten**, Nahstufe ungefähr: Hauptfiguren und Bosse 120.000 bis 250.000, normale Gegner 60.000 bis 100.000, Waffen 50.000 bis 80.000 Dreiecke. Der Umriss darf nirgends sichtbar eckig sein. Nanite wird in Unreal getestet, auch für Figuren.
3. **Eigene gebackene Karten je Modell** aus dem hochauflösenden Modell: Normalen, Umgebungsabschattung, Krümmung, Dicke. 2048 Pixel als Standard, 4096 für Hauptfiguren, Waffen in der Hand und Bosse.
4. **Eigenes Material je Werkstoff**: Jeder Werkstoff an einem Modell hat eigene Werte für Farbe, Rauheit, Metall und feine Struktur. Haut und dünne Schalen lassen Licht durch. Stoff hat sichtbares Gewebe, Leder Poren und Knicke, Lack platzt an Kanten ab, blankes Metall liegt darunter.
5. **Abnutzung mit Grund**: Kratzer an Kanten, Schmutz in Vertiefungen, Öl an Gelenken, Staub von oben, Schlamm unten. Nie gleichmäßig verteilt.
6. **Gescannte Oberflächen als Grundlage** sind erlaubt und erwünscht, nur CC0, zum Beispiel von Poly Haven oder ambientCG. Jede mit Quelle und Lizenz in `ki-und-assets.md`.

## Prüfung

- Bilder in realistischem Licht mit HDRI, nicht vor flachem Grau: ganz, aus 2 m, aus 50 cm, dazu ein Graubild ohne Material und eines mit Gitternetz.
- Ehrlich gegen heutige Spiele vergleichen, nicht gegen unsere letzte Fassung. Sieht etwas nach Plastik, Ton, Holz oder Spielzeug aus, ist es nicht fertig.
- Jeder Export wird zurückgelesen: keine flachen oder stark verzogenen UVs, kein Materialplatz ohne Karten. Bei Ovid 1db6479 hatten 728 Dreiecke der Nahstufe flache UVs, die Form selbst war in Ordnung.
- Zu jedem Modell gehört eine JSON mit der Zuordnung je Materialplatz: Karten für Farbe, Normalen, Abschattung, Rauheit, Metall und Dicke, Farbraum, Normalenrichtung und Werte für Stoff, Haut oder Metall. Danach legt Bau und Test die Materialien in Unreal an. Keine Bildpfade im FBX.
- **Erst ein Musterstück fertig machen und dem User zeigen. Keine Serie vor seinem Ja.**

## Musterstücke

| Muster | Wer | Warum |
| --- | --- | --- |
| Tender Ovid, zuerst Gewand und Hände | 3D-Modelle | Stoff, Leder, Metall, der User spricht dort schon darüber |
| Läufer | 3D-Gegner | häufigster Gegner, Haut, Panzer, Bernstein |
| 8 × 8 m Straßenrand mit drei Pflanzen, Baumfuß und Boden | 3D-Pflanzen | User: "auch die straßen sehen beschissen einfach und langweilig aus" |

Nach dem Ja in dieser Reihenfolge: Spare mit Rüstung, Sturmgewehr und Patience, übrige Gegner, Bosse, Trupp, Drohnen, danach die Welt an den Stellen, die man aus der Nähe sieht.

## Zwei Fragen vor jeder Abnahme

Anlass: Das Blockmodell von Spare 01 Mittel 790e07a war sauber gebaut, sah aber aus wie ein Klonkrieger aus Star Wars. [Main, 2. Januar 2027]

1. **Woran erinnert das auf den ersten Blick?** Fällt jemandem ein bekanntes Spiel, ein Film oder eine Marke ein, geht es zurück. Das gilt für Umriss, Helm, Abzeichen, Farben und Namen, auch bei Waffen, Drohnen und Gegnern.
2. **Erkennt man den bestätigten Entwurf wieder?** Modell und Entwurf im selben Ausschnitt nebeneinander, dazu beide nur als schwarzer Umriss. Weicht der Umriss ab, beginnt kein Hochmodell.

## Platz

Das ZIP darf 512 MiB haben. Lieber weniger Modelle und Varianten als viele schlechte. Ein Satz aus drei Karten mit 2048 Pixeln kostet im Spiel grob 8 bis 12 MB, mit 4096 Pixeln grob das Vierfache. Das ist eine Schätzung, gemessen wird in Unreal. Gespart wird bei der Zahl der Varianten, bei weit entfernten Dingen und bei doppelten Karten, nicht bei dem, was man direkt vor sich hat.

### Hochrechnungen aus den Musterstücken

Rohdaten vor dem Packen, wenn nichts anderes dabeisteht. Was davon im ZIP landet, zeigt erst der gepackte Bau.

| Bereich | Annahme | Rohdaten |
| --- | --- | --- |
| Alle Gegner des Kerns mit Varianten, Brutling, Eiern und beiden Bossen | 2048, Bosse zusätzlich je einmal 4096, gleiche Werkstoffe geteilt | rund 345 MB |
| Dasselbe | alle Karten getrennt, je Boss zweimal 4096 | rund 470 MB |
| Figuren: Ovid, Spare mit drei Rüstungen, fünf vom Trupp | 2048, jede Figur mit eigenen Karten | rund 189 MiB, mit 4096 rund 364 MiB |
| Figuren und Waffen mit gemeinsamen Detailkarten | Ovid mit 1024, zwei Grundköpfe samt Haaren, acht Waffen, drei Rüstungen, die sich Spare und der Trupp teilen | **rund 72 MB geschätzt, mit Deflate gepackt**, `modelle/ovid-standtest.md` auf `jam/modelle` 3595bb7. Mit Ovid in 2048 oder fünf eigenen Köpfen zusätzlich nur zwei Rüstungen |
| Sechs Räume des Kerns | wie die Werkstattprobe, `welt-modelle/werkstatt.md` auf `jam/welt` 7f156ab | **rund 62 MB, als ZIP gepackt**, mit drei Nestbereichen 80 MB |
| Kernwald mit 8 Pflanzenarten und 3 Baumfamilien | 4 Kartensätze 4096, 24 mit 2048, Detailstufen ohne Nanite | 936 bis 1.040 MiB, davon allein Texturen nach BC-Kompression rund 533 MiB. **Passt nicht ins ZIP** |
| Derselbe Wald mit Mischauflösung, dazu Gelände und Straßen | Boden und Borke 2048, Blätter 1024, Kleinteile 512, gemeinsame Detailkarten | **116 MB, schon mit Deflate gepackt**, `pflanzen/bruchstelle-budget.md` auf `jam/pflanzen` c02cbd8. Fünf Pflanzen und die Kronen darin sind noch alte Modelle |

### Vorläufige Aufteilung des ZIP

Vorschlag von Main, gepackte Größe. Der erste gepackte Bau entscheidet, ob sie stimmt.

| Bereich | Höchstens |
| --- | ---: |
| Wald, Boden, Straßen | 120 MB |
| Welt mit Räumen und Nest | 90 MB |
| Gegner und Bosse | 100 MB |
| Figuren und Waffen | 80 MB |
| Drohnen | 10 MB |
| Ton, Musik, Stimmen | 40 MB |
| Programm, Interface, Reserve | 60 MB |

**Stand 2. Januar: Die Aufteilung geht noch nicht auf.** [Main]

| Bereich | Schätzung |
| --- | ---: |
| Wald, Boden, Straßen | 116 MB |
| Welt mit Räumen, Nest und Außenanlagen, dritte Rechnung ohne den neunfach gezählten Schrein | 114,53 MB |
| Gegner und Bosse mit Varianten, kompakten Netzen und drei neuen Köpfen in voller Größe | 212,03 MB |
| Figuren und Waffen | 72 MB |
| Drohnen | 10 MB |
| Ton, Musik, Stimmen | 40 MB |
| Interface und Effekte | 10 MB |
| **Summe ohne Programm** | **rund 575 MB** |

- Der Bau bricht über 480 MiB ab, das sind 503 MB. Die Jam-Grenze sind 512 MiB, also 537 MB. **Schon ohne Engine und Programm liegen wir rund 71 MB über unserer und 38 MB über der Jam-Grenze.**
- Die Gegnerschätzung ist eine Probe an den Quelldaten: Karten in BC1, BC5 und BC3 mit allen Mips, echte FBX, alles mit Deflate. Mit geteilten Detailkarten und kleineren Körperkarten wären es 157,02 MB, mit 2048 statt 4096 für die Schalen der Bosse 107,41 MB. Entschieden wird das erst nach Packmessung und Bildvergleich.
- **Ab sofort:** keine neuen Gegnervarianten mit eigenen Kartensätzen. Varianten entstehen über Masken, Farbe, Abnutzung, Zusatzteile und Größe. Feine Struktur kommt aus Detailkarten, die sich alle Gegner teilen. Kopf, Maul und Augen behalten die volle Größe.
- Die ältere Planung auf `jam/technik` (`technik/empfehlung.md`) rechnet mit 150 MB für Engine und Programm. Die 60 MB in der Tabelle oben samt Interface und Reserve waren von Main zu knapp angesetzt. **Gemessen ist die Größe des Programms noch nie.**
- Die Schätzungen der 3D-Threads rechnen mit Deflate. Im Spiel packt Unreal die Inhalte selbst, das Ergebnis kann kleiner oder größer sein.
- Bis zur Messung wird an fertigen Modellen nichts gekürzt und nichts neu verteilt. Zuerst misst Bau und Test das Spiel ohne unsere Modelle, danach dieselben Modelle mit verschiedenen Packeinstellungen. Dann gilt die Reihenfolge aus [platz-sparen.md](platz-sparen.md).
- Die Sparlisten der 3D-Leitung sind fertig: `3d-leitung/sparliste-welt.md` und `gegnergroesse.md` auf `jam/3d-leitung` ac4539d. Die Welt käme damit auf 89,77 MB. Mit beiden Listen läge alles zusammen bei rund 445 MB, dazu kommt das Programm. Was man direkt vor sich hat, kommt zuletzt.

### Speicher im Repo

GitHub gibt 10 GiB LFS-Speicher kostenlos, am 2. Januar waren rund 4,8 GiB belegt. Jede Fassung zählt dauerhaft, die Historie bleibt unverändert. Deshalb: Hochmodelle, 4096er-Sätze und Vergleichsfassungen bleiben gesichert auf dem Rechner des Threads. Ins Repo kommt nur, was importiert wird. Mehr als 100 MB in einem Push nur nach Rückfrage bei Main.

**Feine Struktur kommt aus gemeinsamen Detailkarten.** Bei Ovid war 2048 aus 2 m praktisch gleich gut wie die Vorlage, aus 50 cm fehlten Gewebe, Poren und Stiche. Diese kommen aus kleinen kachelnden Karten, die sich alle Modelle mit demselben Werkstoff teilen. Die Form, die Abnutzung und die Farbe bleiben je Modell eigen. [Main. Versuch 3595bb7: Stiche und Kordeln bleiben auch bei 1024 gut erkennbar, Haut wird zu glatt. Hände und Gesichter bekommen deshalb eigene Karten in voller Größe.]

Normale Gegner bekommen 2048. Beim Läufer war aus 2 m fast kein Unterschied zu 4096 zu sehen, 37 statt 79 MB. [Main]

## Licht

Das indirekte Licht ist im Spiel bisher ausgeschaltet (`r.DynamicGlobalIlluminationMethod=0`). Ohne indirektes Licht und Spiegelungen wirken auch gute Materialien billig. Lumen und gute Spiegelungen werden mit dem ersten Bau verglichen und gemessen, Ziel bleiben 60 Bilder pro Sekunde.
