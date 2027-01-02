# Übergabe 3D-Gegner

## Ziel und Entscheidungen

Der [ganze Läuferkopf 06](laeufer-06.md) ist eine statische Probe für den häufigsten Gegner. Der Maßstab für glaubwürdige Werkstoffe und Abnutzung ist Helldivers 2. Die eigene Form bleibt erhalten. Der aktuelle Auftrag endet am Hals. Vor weiteren Körperteilen und Serien steht die Sichtprüfung durch die 3D-Leitung und das Urteil des Users.

User zu 03 im Wortlaut

> Insgesamt nicht schlecht. Ich hoffe, die Moos und sowas sind dynamisch, das heißt, dass es jedes Mal irgendwie ein bisschen anders startet oder manchmal auch gar nicht.
>
> Dann denke ich, dass das Material noch nicht wirklich perfekt ist, weil man an vielen Stellen sieht, dass es mehr oder minder eine Ebene ist, mit gefakten Linien aufgezeichnet. Dieser 3D-Effekt des Models ist noch nicht wirklich gut.
>
> Gute Ideen insgesamt, aber zum einen muss das Material optimiert werden. Ich denke, diese tiefen Risse zum Beispiel müssen im Modell drin sein, auch die feinen Risse vielleicht, und nicht im Material oder das Material muss anders sein. I don't know, ich bin ja nicht der Experte drin, das ist ja deine Aufgabe.
>
> Ich würde mal sagen, wir sind so bei vielleicht 60% von dem, was ich nachher als reales Modell brauche. Wie gesagt guck du dir bitte bei Google Bildern an, wie Helldiver seine Monster hat und wie diese aussehen. Dann vergleich die, wie unsere Sachen aussehen, und dann wirst du feststellen, dass unsere aussehen, beschissen im Gegensatz zu denen von Helldiver.

Früheres Urteil der Projektleitung zu [Brutling und Ei](brut.md) im Wortlaut

> Jetzt sieht man sofort, dass er zur Brutmutter gehört, unangenehm und frisch geschlüpft. Genau richtig.

Urteil der Projektleitung zu 05 im Wortlaut

> Der Weg stimmt. Im Graubild sieht man zum ersten Mal gewachsene Schichten, einen glaubwürdigen Bruch und echte Haut. Genau das fehlte 03 und 04. Das Urteil hat der User, ich lege ihm den Vergleich vor, sein Wort geht vor.

Für den Läufer liegt nach 03 kein neues Userurteil vor. Die Projektleitung hat die Richtung von 05 zur Ausarbeitung des Kopfes ausgewählt.

## Versuche und Sicherungen

- [02](stand.md) enthält die bisherigen Figuren, Skelette, Maße und Bewegungen. Die optische Abnahme wurde zurückgenommen. Die Spielintegration bleibt davon getrennt.
- [03](laeufer-03.md) und [Unreal-Testpaket](laeufer-ue.md) vergleichen Auflösungen und Fernstufen. Kritikpunkte sind gemalte Fugen, gleichmäßiger Bewuchs und flache Oberflächen.
- [04](laeufer-04.md) hat gebrochene Schalen und acht Moosgruppen. Die [Auswahltabelle](../../art-source/export/enemies/Runner04/spawn.json) sieht 16 Zustände vor, darunter zwei kahle. Die einmalige Auswahl je Tier und Übertragung an alle Clients müssen im Spiel noch eingebaut werden.
- [05](laeufer-05.md) prüft Scans und Schichtaufbau an der einzelnen Platte. Die Anschlüsse an den alten Kopf schneiden sich. Die alte Platte deshalb nicht einfach auf das Tier aufsetzen.
- [06](laeufer-06.md) ersetzt den Kopf als Ganzes. Beim ersten Umbau schnitten sich Flächen an Braue, Hauer und Zähnen. Die Korrektur begrenzt den Versatz an der Braue und lässt die Zahnkragen erst außerhalb der Fassungen wachsen.
- Die lokalen Sicherungen liegen im ignorierten Verzeichnis `art-source/enemies/.local`. Runner04 enthält die alte Vergleichsszene und Karten, Runner05 die zehn [CC0-Eingaben](../../art-source/enemies/scans05.json), Shield05.blend und Sample05.blend. Runner06 enthält Head06.blend mit gepackten Bilddaten. Ein frischer Klon enthält die Skripte und [Importdateien](../../art-source/export/enemies/RunnerHead06), die lokalen Sicherungen sind nur auf dem Arbeitsrechner verfügbar.

## Haltepunkt 06d · hier weitermachen

Angehalten am 2. Januar 2027 auf Anweisung von Main, mitten in der Überarbeitung nach dem Urteil der 3D-Leitung zu 06. Kein Blender-Prozess und keine Sperre dieses Threads sind offen.

Testbilder des Hochmodells in halber Netzauflösung, 840 × 560 Pixel, keine Spielfassung: [Maul](laeufer-06d-maul.webp) · [Seitenlicht](laeufer-06d-seitenlicht.webp) · [Auge und Braue](laeufer-06d-auge.webp) · [Grau](laeufer-06d-grau.webp)

**Urteil der 3D-Leitung zu 06, gekürzt:** Zahnwurzeln wie eckige Pyramiden. Stirn endet in einer glatten Vieleckfläche. Scharf begrenztes braunes Band am Hauer, Längsrillen wie Holzfasern. Nebenaugen und Bruchwand verlieren im Graubild ihre Form. Iris wirkt radial lackiert.

| Bereich | In 06d geändert | Was noch fehlt |
| --- | --- | --- |
| Zähne | Niedriger runder Zahnfleischsaum mit Spalt, langer schmaler Schmelz, schräger Öffnungsrand läuft sauber aus | In voller Auflösung prüfen |
| Hauer | Faltige Hautscheide mit überstehendem Rand, breite Rinnen in Gruppen, brauner Ansatz läuft weich aus, polierte Arbeitsflächen | Scheide wirkt am Rand noch dünn, Elfenbein zur Spitze hin sehr glatt |
| Stirnspitze | Stumpfer überhängender Haken, Hornkappe mit Riefen und Wuchsstufen | **Größter Mangel.** Die letzten rund 10 cm wirken im Bild weiter glatt, die Riefen sind kaum zu sehen |
| Panzer | Neue Schicht aus Kalkkruste über dunklem Horn, Maßstab in echten Zentimetern | Erinnert stellenweise an Holz oder Birkenrinde. Maserung auf der Hornkappe brechen, mehr Poren und Abplatzer |
| Zunge und Zahnfleisch | Breite, körnige, mattere Zunge mit Mittelfurche, Fasern im Zahnfleisch | Glanzstreifen oben am Zahnfleisch ist noch zu breit |
| Auge und Bruchwand | Aus dem abgebrochenen Lauf übernommen: mehr Sprenkel, Reflex über der Linse, dichteres Netz | Abweichung am neuen Netz nicht gemessen. 10,12 mm an der Braue gilt für den Stand davor |

**Geprüft in halber Auflösung:** Spielnetz 0 Kontakte. Hochmodell 7 Kontakte, alle an der linken Schnabelspitze bei X = 113,1 / Y = 2,2 / Z = 27,8 cm, `CheekL` mit sich selbst und mit `TempleL`. Schließweg: mindestens 4,12 mm senkrechter Abstand im Spielnetz und 5,09 mm im Hochmodell.

**Nicht gemacht:** Hochmodell mit Faktor 12, UVs, Backen, FBX und Rückimport, Bilder der Spielfassung, Vergleichstafeln, Messung des Formverlusts. Der Importordner enthält weiter die alte Fassung 06.

**Korrektur:** Der Lauf vor dem Modellwechsel endete im Hochmodell mit 236 Kontakten an Kieferrückseite und Braue. Die Ursache ist behoben, der Zahnfleischwulst bog sich hinten unter die Gelenkhaut.

**Nächste Schritte**

1. In `rostrum()` in [head06.py](../../art-source/enemies/head06.py) das Relief zur Spitze hin verstärken und die Holzwirkung brechen. Die 7 Kontakte dort lösen, zum Beispiel indem `push` bei den Flächen `Cheek` und `Temple` vor der Spitze früher ausläuft.
2. Mit Faktor 6 bauen und in einem Zug check06.py, check06.py mit `high`, bite06.py und look06.py mit `high test` parallel laufen lassen. Das dauert rund 30 Sekunden. Nur Blender-Bilder brauchen die gemeinsame Sperre.
3. Erst wenn die Testbilder neben den Fotos bestehen: Faktor 12, beide Prüfungen, unwrap06.py, export06.py, bake06.py, danach die Bilder und proofs06.py. Das Netz hat nach der letzten Zählung 79.916 Dreiecke, die Grenze liegt bei 80.000.
4. [laeufer-06.md](laeufer-06.md) mit den neuen Messwerten und der Tabelle je Bereich erneuern, dann an die 3D-Leitung.

**Lokale Sicherungen** unter `art-source/enemies/.local/Runner06`: `abbruch-c` ist der Stand beim Abbruch samt Berichtsentwurf, `zwischenstand-d` der Stand 06d mit Netzdaten, Testbildern und Hilfsskripten, `stand-06e` der Stand 06e (`Head06e.blend`, 351 MB), `stand-06f` der aktuelle Vollauflösungsstand 06f (`Head06f.blend`, 351 MB, Logs, PNG-Renderings und `*06f.py`). Die Skripte der älteren Sicherungen erwarten den alten Arbeitsordner und müssen beim Umzug angepasst werden.

## Stand 06f · Gezielte Nachschliff-Runde vor dem 2K-Bake (2. Januar 2027)

Urteil von Main zu 06e (über die 3D-Leitung) im Wortlaut:

> „Das ist das beste Modell, das wir bisher haben.“

Vor dem 2K-Bake wurden gezielt die vier von Main und 3D-Leitung genannten Punkte in den neuen Skripten [head06f.py](../../art-source/enemies/head06f.py), [grid06f.py](../../art-source/enemies/grid06f.py), [check06f.py](../../art-source/enemies/check06f.py), [bite06f.py](../../art-source/enemies/bite06f.py) und [look06f.py](../../art-source/enemies/look06f.py) umgesetzt (06/06d/06e und `RunnerHead06` unverändert):

**Vollauflösungsbilder des Hochmodells (`S = 12`, 1.296 × 864 Pixel, Seitenlicht und Grau):**
- 2 m: [Seitenlicht](laeufer-06f-200cm-seitenlicht.webp) · [Grau](laeufer-06f-200cm-grau.webp)
- 50 cm Auge & Hauer-Scheide: [Seitenlicht](laeufer-06f-50cm-seitenlicht.webp) · [Grau](laeufer-06f-50cm-grau.webp)
- 52 cm Stirnspitze: [Seitenlicht](laeufer-06f-stirn-52cm-seitenlicht.webp) · [Grau](laeufer-06f-stirn-52cm-grau.webp)
- 60 cm Maul & Kinn: [Seitenlicht](laeufer-06f-maul-60cm-seitenlicht.webp) · [Grau](laeufer-06f-maul-60cm-grau.webp)
- 90 cm schräg vorn: [Seitenlicht](laeufer-06f-schraeg-90cm-seitenlicht.webp) · [Grau](laeufer-06f-schraeg-90cm-grau.webp)

**Geprüfte Maße und Geometrie (`S = 12`):**
- **Hochmodell:** 70 Teile, 11.434.248 Dreiecke, Ausdehnung X/Y/Z `76,954 × 126,625 × 86,944 cm`, **0 Kontakte** (`check06f.py high`).
- **Spielnetz-Gitter:** 70 Teile, 79.916 Dreiecke (unter 80.000), Ausdehnung `76,950 × 126,623 × 86,838 cm`, **0 Kontakte** (`check06f.py`).
- **Schließweg (`bite06f.py`, 6,5°):** mindestens **2,70 mm** im Spielnetz und **5,16 mm** im Hochmodell (`ambiguous_cells = 0`).

**Die vier behobenen Punkte (+ optionale Details):**
1. **Stirnmitte (`Crown` vorn) & Schnabelspitze:** Längsrippe entfernt, vier breite blockige Plattenstufen statt sieben enger Riefen, abgeplatzte Kalkkruste und eingestanzte 3D-Poren auch auf der vorderen Stirnmitte; Schnabel- (`Beak`) und Kinnkappe (`ChinTip`) asymmetrisch ausgebrochen, gestuft und abgenutzt statt glatter Dreiecks-/Rautenfacette.
2. **Hauer & Scheide:** Glatter kantiger Sockelabsatz entfernt; dicke, tief gefaltete Hautmanschette direkt aus der Wangenöffnung heraus mit wulstigem überhängendem Rand. An der Hauerspitze schräge Gebrauchs-Kratzer, kleine Ausbrüche und dunkler Schmutz in den Rillen.
3. **Fühler (`Fan`):** Nach [Vorlage A1](../concept-art-figuren/3d/a1/vorlage.webp) auf rund 26 cm Spannbreite (Halbbreite bis 13 cm) verbreitert, mit neun strahlenförmigen 3D-Chitin-Rippen, dunkler zurückgesetzter Membran und wulstigem, leicht gekerbtem/abgenutztem Rand statt glattem orangem Laubblatt.
4. **Auge (50 cm):** Zentrale Linsen-Eindellung entfernt (sauber konvexe, artefaktfreie Hornhaut), Rauheit gesenkt (`0.042`) und klare nasse Glanzschicht (`Coat Weight 1.0`, `Coat Roughness 0.022`, `IOR 1.43`) für lebendigen Glanzpunkt über Pupille und Iris. Frontzähne zusätzlich minimal asymmetrischer gehalten.

**Noch offen:**
- Die äußerste Randkante des Fühlers läuft am letzten Abschlussring leicht stumpf-gerade aus (`TipFan`), ist aber aus 2 m stimmig im Umriss.

## Stand 06f · Spielfassung & Vergleich Hochmodell vs. Spielfassung (2. Januar 2027)

Form 06f wurde von 3D-Leitung und Main abgenommen. Nach der ergänzenden Vorgabe von Main (feine Poren & Kratzer auf der vordersten Schnabelfläche, schärfere Hauer-Rillen) wurde die gesamte Spielfassungs-Kette über [unwrap06f.py](../../art-source/enemies/unwrap06f.py), [export06f.py](../../art-source/enemies/export06f.py), [bake06f.py](../../art-source/enemies/bake06f.py), [look06f.py](../../art-source/enemies/look06f.py) und [proofs06f.py](../../art-source/enemies/proofs06f.py) nach [RunnerHead06f](../../art-source/export/enemies/RunnerHead06f/) durchgeführt (`RunnerHead06` blieb unverändert).

Vollständiger Bericht, Größen, Formverlust-Tabelle und alle Vergleichstafeln: [laeufer-06f.md](laeufer-06f.md).

- **Export (`RunnerHead06f`):** `22.186.322` Byte roh vor Kompression inkl. **LOD0** (`79.916` Tris), **LOD1** (`31.966` Tris), **LOD2** (`12.785` Tris), drei 2K-Karten (`Color` sRGB, `Normal` **DirectX `-Y`**, `ARCT` linear) und zwei gemeinsamen 512er-Detailkarten (`Mineral`, `Hide`). Alle drei FBX-Stufen nach Rückimport mit `0` flachen UVs, `0` unerwartet offenen/umgedrehten/nicht-mannigfaltigen Kanten; LOD0 mit `0` Kontakten, `63,83 %` UV-Belegung und `0` Überlappung.
- **Formverlust (`check.json`):** Braue `p95 = 1,829 mm / max = 8,865 mm`, Stirn `p95 = 2,083 mm / max = 7,752 mm`, Schnabelspitze `p95 = 0,551 mm / max = 1,214 mm`, Hauer-Scheide `p95 = 1,301 mm / max = 4,157 mm`, Schläfe/Augen `p95 = 1,493 mm / max = 6,490 mm`, Fühler `p95 = 2,427 mm / max = 4,768 mm`.
- **Vergleichstafeln (Hochmodell vs. Spielfassung):** [50 cm Seitenlicht](laeufer-06f-vergleich-50-seitenlicht.webp) · [50 cm Grau](laeufer-06f-vergleich-50-grau.webp) · [2 m Seitenlicht](laeufer-06f-vergleich-200-seitenlicht.webp) · [2 m Grau](laeufer-06f-vergleich-200-grau.webp) · [52 cm Stirn & Schnabel](laeufer-06f-vergleich-stirn-52.webp) · [90 cm schräg](laeufer-06f-vergleich-90-seitenlicht.webp) · [Gitternetz](laeufer-06f-game-netz-200.webp).
- **Lokale Sicherung:** `art-source/enemies/.local/Runner06/stand-06f-bake` (`Head06f.blend`, Logs, PNGs, `*06f.py`).
- **Nächster Schritt:** Abnahme der Spielfassung 06f durch 3D-Leitung und Main; danach Ableitung auf den ganzen Läufer inkl. Kartenvergleich (geteilte Detailkarten + größenabhängige Körperkarten).

## Stand 06e · Vollauflösung zur Formprüfung (2. Januar 2027)

Überarbeitet nach dem Haltepunkt 06d in den neuen Skripten [head06e.py](../../art-source/enemies/head06e.py), [grid06e.py](../../art-source/enemies/grid06e.py), [check06e.py](../../art-source/enemies/check06e.py), [bite06e.py](../../art-source/enemies/bite06e.py) und [look06e.py](../../art-source/enemies/look06e.py). Fassung 06, 06d und der Exportordner `RunnerHead06` wurden nicht überschrieben. Spielfassung, UVs und gebackene Texturen folgen erst nach Formfreigabe der 3D-Leitung.

**Vollauflösungsbilder des Hochmodells (`S = 12`, 1.296 × 864 Pixel, Seitenlicht und Graubild ohne Karten):**
[2 m Seitenlicht](laeufer-06e-200cm-seitenlicht.webp) · [2 m Grau](laeufer-06e-200cm-grau.webp) · [50 cm Auge & Braue](laeufer-06e-50cm-seitenlicht.webp) · [50 cm Grau](laeufer-06e-50cm-grau.webp) · [52 cm Stirnspitze](laeufer-06e-stirn-52cm-seitenlicht.webp) · [52 cm Stirn Grau](laeufer-06e-stirn-52cm-grau.webp) · [60 cm Maul](laeufer-06e-maul-60cm-seitenlicht.webp) · [90 cm schräg vorn](laeufer-06e-schraeg-90cm-seitenlicht.webp)

**Geprüfte Maße und Geometrie (`S = 12`):**
- **Hochmodell:** 70 Teile, 11.434.248 Dreiecke, Ausdehnung X/Y/Z `76,952 × 122,962 × 82,543 cm`, **0 Kontakte** (`check06e.py high`).
- **Spielnetz-Gitter:** 70 Teile, 79.916 Dreiecke (unter Grenze 80.000), Ausdehnung `76,949 × 122,962 × 82,306 cm`, **0 Kontakte** (`check06e.py`).
- **Schließweg (`bite06e.py`, 6,5°):** mindestens **2,74 mm** senkrechter Abstand im Spielnetz und **5,28 mm** im Hochmodell (`ambiguous_cells = 0`).

**Vergleich mit echten Naturfotos je Bereich** (nach über 50 angesehenen Makro-Nahaufnahmen von Nashorn-, Hirsch- und Laufkäfern sowie Taschenkrebs, Großer Seespinne, Kokosnusskrabbe und Hummern, siehe [Quellen](ki-und-assets.md)):

| Bereich | Was die Naturfotos zeigen | Was Läuferkopf 06e zeigt | Was noch fehlt / offen ist |
| --- | --- | --- | --- |
| **Panzer** | Nashorn- und Laufkäfer (`Oryctes`, `Carabus`) zeigen hartes, stumpf-seidiges Chitin mit eingestanzten runden Punktgrübchen (Punctation) in Clustern, nie lange parallele Holzfasern. Taschenkrebs (`Cancer pagurus`) und Kokosnusskrabbe (`Birgus latro`) zeigen gestaffelte Plattenschuppen und bröckelige Kalkkruste. | `bark_platanus` und alle parallelen Streifen (`sin(13*y)`, `sin(74*t)`, UV-gestreckte Texturen) entfernt. 3D-Triplanar-Abtastung in echten cm, zweiskalige eingestanzte 3D-Chitin-Poren im Hochmodell und dicke, inselartig abplatzende Kalkkruste auf dunklem Chitin. | Auf dem schmalen vorderen Mittelstreifen der Stirn (`Crown`) bleiben wegen des Gitterverhältnisses (`du/dv`) im Graubild noch leichte längs laufende Rillenreste. |
| **Stirnspitze** | Nashornkäfer-Horn und Taschenkrebs-Stirnrand sind massiv, gestuft, mit Poren, Macken und abgestumpfter Stoßkante statt glattem Kegel. | Gestaffelte Querstufen, muschelige Ausbrüche, eingestanzte Poren bis nach vorn und abgestumpfte, leicht gekerbte Kappen (`Beak`, `ChinTip` in `grid06e.py`) statt glattem Tropfen. | Feine Mikro-Risse an der äußersten Stoßkante noch schlicht; erst im Spielmodell zeigt sich, wie viel der Poren bei 2048 px erhalten bleibt. |
| **Bruchkante** | Kalkschalen und Austern brechen in harten, versetzten Stufen mit scharfen Schattenkanten. | Starke, gestaffelte Brauenplatten mit scharf abgesetzter Kalkkruste und tiefem Ausbruch über dem Auge, klar im Graubild ohne Textur sichtbar. | Formverlust beim Backen auf das 79.916-Dreiecke-Spielnetz noch nicht neu gemessen. |
| **Haut** | Grobe, versetzte Leder- und Schuppenfelder mit feinen Falten ums Lid (Krokodil, Chamäleon). | Tiefe Falten und Schuppenfelder an Schläfe und Gelenk, feinerer Übergang zum Lid. | Unverändert zu 06d; Schläfenfelder bleiben etwas kleinteiliger als beim Krokodil. |
| **Auge** | Schweres Oberlid, gesprenkelte Iris mit Tiefe, schmaler feuchter Lidrand ohne Knick in der Linse. | Glatte, ungestörte Linse ohne Artefakte, tief gesprenkelte goldene Iris, schmaler feuchter Saum, klare Nebenaugen. | Keine eigene brechende Hornhaut; Prüfung im dunklen Waldlicht der Engine steht noch aus. |
| **Hauer** | Flusspferd und Warzenschwein: dicke faltige Scheide, ungleiche Rinnen in Gruppen, polierte Arbeitsflächen. | Faltige Hautscheide, ablaufende Rinnen, polierte Arbeitsflächen, 0 Kontakte. | Scheidenrand wirkt an der Außenkante noch etwas schlank; Elfenbein zur Spitze hin relativ glatt. |
| **Maul** | Krokodilmaul: runde, schmale Zahnhälse in fleischigem Saum, matte körnige Zunge, Glanz nur an feuchten Kanten. | Schlanke Zähne im niedrigen runden Zahnfleischsaum, breite körnige Zunge; zu breiter Glanzstreifen oben am Zahnfleisch auf mattere Rauheit korrigiert. | Bewegung des Kiefers bisher nur über statischen Schließweg (6,5°) geprüft. |
| **Bernstein** | Trübe Krusten neben klarem goldenem Kern. | Nur in Iris und geäderten Fächern aufgegriffen; kein eigenes Bernsteinorgan am Kopf. | Beurteilung am Körper/Hinterleib folgt erst nach Kopffreigabe. |

**Ehrlicher Vergleich mit Helldivers 2:**
Gegen den Brood Commander und Charger Behemoth halten die gestaffelten Brauenplatten, die eingestanzten Poren im dunklen Chitin, die abgeplatzte Kalkkruste und der Lidschatten in 50 cm und 2 m jetzt deutlich besser stand. Im Seitenlicht und im Graubild wirken Panzer und Stirnspitze erstmals wie harte, gelebte Schale statt Holz oder glattem Ton. Schwächer als Helldivers 2 bleiben die noch leicht länglich wirkende Mitte der vorderen Stirn (`Crown` vorn) sowie der noch ungetestete Sprung ins Spielmodell (UVs, 2048er-Bake, Detailkarten in Unreal-Licht).

**Nächster Schritt:** Rückmeldung der 3D-Leitung zu 06e abwarten. Bei Formfreigabe sofort Spielmodell-Kette (`unwrap`, `export`, `bake`, Rückimport, Formverlust-Messung und Vergleichstafeln 50 cm / 2 m).

## Prüfstand und Weiterarbeit

[Nachbau, Skripte, Bildvergleich, Mängel und Messwerte](laeufer-06.md) · [Prüfprotokoll](../../art-source/export/enemies/RunnerHead06/check.json) · [Quellen](ki-und-assets.md)

Hochmodell mit 11.392.680 Dreiecken, Spielfassung mit 79.620. Ausdehnung über alle Teile einschließlich Hauer und Fächer nach dem Rückimport in Zentimetern entlang X, Y und Z rund 77,11 × 123,10 × 81,88. Der offene Halsring mit 230 Kanten liegt bei X = 42 cm. In der Ruhepose wurde kein Schnitt gefunden. Blick, Kiefer und Fächer sind unbewegt. Es gibt keine eigene Bernsteinkapsel am Kopf.

Die Angaben in diesem Abschnitt gelten für die Fassung im Importordner. Vor der Übernahme in die Figur den Anschluss an die Halsöffnung planen, Platz für die Bewegung von Liddach, Kiefer und Fächern lassen und die Passform für alle Bewegungen neu prüfen. Beim Einbau normales und indirektes Licht im dunklen Wald vergleichen. Die Detailkarten und der Glanz des Auges müssen sich auch dort bewähren. Die Ableitung auf den ganzen Läufer und andere Gegner ist noch offen.

## Varianten und Körperkarten

Die aktuelle Vorgabe gilt für alle Gegner. Neue Varianten nutzen denselben Kartensatz. Masken, Farbe, Abnutzung, Größe und Anbauteile bringen Abwechslung. Die kachelnden Details für Panzer, Haut, Horn und Metall werden gemeinsam genutzt. Kopf, Maul und Augen behalten die volle Auflösung. Vorhandene Inhalte bleiben vollständig erhalten.

Erst nach bestandener Kopfform folgt der Vergleich des ganzen Läufers. Bei identischer Kamera und Beleuchtung werden die heutigen Karten den geteilten Details mit nach Körperteilgröße abgestuften Karten gegenübergestellt. Aus zwei Metern darf kein Unterschied erkennbar sein, aus 50 Zentimetern müssen die Oberflächen weiterhin überzeugen. Der aktuelle Vergleich 04, Hochmodell 06 und Spielkopf 06 beantwortet diese Frage noch nicht.

## Abnahme Läuferkopf 06f, Unreal-Testpaket & Läuferkörper 07 (Blockmodell)

Urteil der Projektleitung (Main) zur Spielfassung `RunnerHead06f` (`9f613d7c`, 2. Januar 2027) im Wortlaut:

> Von 11,4 Millionen auf 80.000 Dreiecke, und man sieht kaum einen Unterschied. Das ist ab jetzt der Maßstab für alle Figuren und Gegner.

- **Unreal-5.9-Testpaket (`art-source/export/enemies/RunnerHead06f/`):** Komplett importfertig mit `SM_RunnerHead06f.fbx` (`LOD0`–`LOD2`), 2K `Color` (sRGB), 2K `Normal` (**DirectX `-Y`**), 2K `ARCT` (Linear mit Alpha), gemeinsamen 512px-Detail-Höhenkarten (`Mineral`/`Hide`), `materials.json`, `check.json` und der neuen Schritt-für-Schritt-Einbauanleitung [UNREAL_IMPORT.md](../../art-source/export/enemies/RunnerHead06f/UNREAL_IMPORT.md) (inkl. Augen-Clear-Coat, Nässe, Detail-Maskierung und Prüfcheckliste).
- **Läuferkörper `07b` · Überarbeitetes Blockmodell & Umrissprüfung nach Mains 5 Massenpunkten (`art-source/enemies/block07b.py`):**
  - **Unveränderter 51-Knochen-Skelettvertrag** (`runner.skeleton()` / `Beetle_Runner.json`, alle 13 Clips und 8 abbrechbaren Teile kompatibel).
  - Alle 5 Korrekturen von Main umgesetzt: (1) Beine ohne glatte Röhren – dicke Muskelpakete an Schulter/Oberschenkel, geknickte Gelenke mit Kondylen-Knoten, gebrochener Panzer nur vorn, Vorderbeine ~2× stärker; (2) Flügelplatten +25 % größer (`255,6 cm` Länge, `209 cm` Höhe) mit gebogener Innenseite, weit gezogenen Spitzen und zackigem Unterrand; (3) `RunnerHead06f` bleibt unverändert auf `1,00×` und sitzt durch den größeren Rumpf/Platten tief und kompakt zwischen den Schultern (Kopftrefferzone bleibt voll erhalten; Gesamtausdehnung in Ruhe `358,1 × 274,6 × 211,1 cm`, Körper-/Flügel-/Vorderbein-Trefferzonen entsprechend ~20–25 % breiter/höher); (4) kräftigerer Rumpf & Bauch, tiefer eingebetteter Bernsteinkern, Fühler auf `1,45×` vergrößert und im Umriss lesbar; (5) keine grünen Moosplatten mehr im Blockmodell.
  - [Umriss- & Schwarz-Silhouettenvergleich 07b neben `a1/vorlage.webp`](laeufer-07b-umriss-vergleich.webp) · [Vier Ansichten 07b](laeufer-07b-ansichten.webp) · [Halsansatz nah 07b](laeufer-07b-hals-nah.webp) (vorheriger Stand `07`: [laeufer-07-umriss-vergleich.webp](laeufer-07-umriss-vergleich.webp)).
- **Läuferkörper `07` · Ungebackenes Hochmodell (`S = 7`, `2,65 Mio.` Körper-Dreiecke, Spielnetz-Basis `54.128` → gesamt `134.044 <= 150.000` mit `RunnerHead06f`) — Pflicht-Halt vor UV/Backen:**
  - Skripte: `art-source/enemies/body07.py`, `art-source/enemies/view_high07.py` (Hochmodell-Rohdaten bleiben lokal unter `/tmp/runner07_high`, nicht im Repo).
  - Umgesetzt: scharf gebrochene, facettierte Stein-/Chitin-Kanten an allen Beinpanzern bündig über den Muskelpaketen (kein welliger Stoffrand, kein Luftspalt), größerer und tief strukturierter gold-bernsteinfarbener Kern (kein glattes Ei, kein Rot), sanft mit Hermite-Rampe angeschlossene `1,45×`-Fühler ohne Stufenknubbel, nahtloser Nackenkragen mit derselben Kalkkruste und 3D-Poren wie `RunnerHead06f`, Sumpf-Schlamm und Abrieb unten (`Z < 44 cm`) sowie dynamische Moosmaske oben (nicht in die Grundfarbe gebacken).
  - Prüfbilder (ungebacken, über `/tmp/jam-blender-run.sh fast`): [3/4 Seitenlicht](laeufer-07-high-34-seitenlicht.webp) · [3/4 Grau ohne Textur](laeufer-07-high-34-grau.webp) · [Vorderbein 50 cm](laeufer-07-high-bein-50cm.webp) · [Hals, Fühler & Bernsteinkern 50 cm](laeufer-07-high-hals-bernstein-50cm.webp).
  - **Nächster Schritt:** Warten auf Mains schnelles Go für das ungebackene Hochmodell `07`; danach sofort UV, 2K- (Fall 1) & 1K-Backen (Fall 3) + 512er Detailkarten (`solo`), komplettes Rig-Exportpaket (`LOD0`–`LOD2`, 13 Clips, 8 Abtrennteile, Maß-JSON), reale BC+Mips-Größenmessung sowie Vergleichstafeln (Hoch vs. Spiel und Fall 1 vs. Fall 3 aus 50 cm & 2 m).
