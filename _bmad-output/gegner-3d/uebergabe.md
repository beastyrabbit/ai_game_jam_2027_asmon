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

**Lokale Sicherungen** unter `art-source/enemies/.local/Runner06`: `abbruch-c` ist der Stand beim Abbruch samt Berichtsentwurf, `zwischenstand-d` der heutige Stand mit Netzdaten, Testbildern und Hilfsskripten. Die Skripte darin erwarten den alten Arbeitsordner und müssen beim Umzug angepasst werden.

## Prüfstand und Weiterarbeit

[Nachbau, Skripte, Bildvergleich, Mängel und Messwerte](laeufer-06.md) · [Prüfprotokoll](../../art-source/export/enemies/RunnerHead06/check.json) · [Quellen](ki-und-assets.md)

Hochmodell mit 11.392.680 Dreiecken, Spielfassung mit 79.620. Ausdehnung über alle Teile einschließlich Hauer und Fächer nach dem Rückimport in Zentimetern entlang X, Y und Z rund 77,11 × 123,10 × 81,88. Der offene Halsring mit 230 Kanten liegt bei X = 42 cm. In der Ruhepose wurde kein Schnitt gefunden. Blick, Kiefer und Fächer sind unbewegt. Es gibt keine eigene Bernsteinkapsel am Kopf.

Die Angaben in diesem Abschnitt gelten für die Fassung im Importordner. Vor der Übernahme in die Figur den Anschluss an die Halsöffnung planen, Platz für die Bewegung von Liddach, Kiefer und Fächern lassen und die Passform für alle Bewegungen neu prüfen. Beim Einbau normales und indirektes Licht im dunklen Wald vergleichen. Die Detailkarten und der Glanz des Auges müssen sich auch dort bewähren. Die Ableitung auf den ganzen Läufer und andere Gegner ist noch offen.

## Varianten und Körperkarten

Die aktuelle Vorgabe gilt für alle Gegner. Neue Varianten nutzen denselben Kartensatz. Masken, Farbe, Abnutzung, Größe und Anbauteile bringen Abwechslung. Die kachelnden Details für Panzer, Haut, Horn und Metall werden gemeinsam genutzt. Kopf, Maul und Augen behalten die volle Auflösung. Vorhandene Inhalte bleiben vollständig erhalten.

Erst nach bestandener Kopfform folgt der Vergleich des ganzen Läufers. Bei identischer Kamera und Beleuchtung werden die heutigen Karten den geteilten Details mit nach Körperteilgröße abgestuften Karten gegenübergestellt. Aus zwei Metern darf kein Unterschied erkennbar sein, aus 50 Zentimetern müssen die Oberflächen weiterhin überzeugen. Der aktuelle Vergleich 04, Hochmodell 06 und Spielkopf 06 beantwortet diese Frage noch nicht.
