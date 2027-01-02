# Läufer 06 · Kopf bis zum Halsansatz

> **Stand 2. Januar 2027:** Dieser Bericht, die Bilder `laeufer-06-*.webp` und der Importordner gehören zur Fassung mit 79.620 Dreiecken. Die 3D-Leitung hat sie nicht freigegeben. Die Skripte sind schon weiter, der Zwischenstand 06d steht in der [Übergabe](uebergabe.md). Ein Nachbau mit den heutigen Skripten ergibt deshalb nicht mehr genau diesen Export.

[Vergleich aus 50 cm](laeufer-06-vergleich-50.webp) · [Vergleich aus 2 m](laeufer-06-vergleich-200.webp) · [Grau ohne Karten](laeufer-06-grau.webp) · [Gitternetz](laeufer-06-netz.webp)

[Spielkopf in Originalgröße](laeufer-06-kopf.webp) · [Auge und Bruchkante](laeufer-06-auge.webp) · [Maul](laeufer-06-maul.webp) · [Übergabe](uebergabe.md)

Links steht der isolierte Kopf von 04, in der Mitte das Hochmodell 06 und rechts die zurückgelesene Spielfassung 06. Kamera und Waldbeleuchtung sind innerhalb jeder Reihe identisch. Die Distanzen beziehen sich auf den jeweiligen Zielpunkt der Kamera. Jede Einzelansicht hat 1.296 × 864 Pixel.

## Vergleich mit Helldivers 2

Beim [Brood Commander](https://helldivers.wiki.gg/wiki/Brood_Commander) kann man auch in kleiner Ansicht den harten Kopfschild vom weichen Gewebe darunter unterscheiden. Beim [Charger Behemoth](https://helldivers.wiki.gg/wiki/Charger_Behemoth) fangen versetzte, teilweise stark ausgebrochene Platten das Licht in unterschiedlichen Winkeln. Die verwendeten Ansichten markieren Trefferzonen farbig. Daraus lässt sich die natürliche Farbe des Materials nur an den unmarkierten Stellen beurteilen.

Beim Läufer trennen die dunkle Schläfe, der vorspringende Brauenrand und die hellen Hauer diese Bereiche deutlich. Der Bruch über dem Auge wirft einen eigenen Schatten. Das stärkste Stück ist der Übergang vom Lid zur rauen Haut. An der Stirnspitze und außen am Hauer fehlen im Vergleich noch kleinere wechselnde Flächen und Gebrauchsspuren. In der Nahansicht ist der Kopf dort zu sauber. Im Spiel fehlen für ein abschließendes Urteil noch der bewegte Körper und derselbe Lichttest im Sumpfwald.

## Beobachtungen vor dem Bau

Für den ganzen Kopf habe ich zusätzlich zu den Vorlagen der Augenplatte 24 Fotos von Tieren, Kiefern und Schädeln betrachtet. Die [Quellen](ki-und-assets.md) dienen nur der Anschauung.

- Beim Hirschkäfer ist der Kopf breit und flach. Der dunkle, fein punktierte Schild streut Licht breit, die inneren Greifkanten der Kiefer zeigen schmale helle Reflexe. Die Kiefer sind an der Basis kräftig und an den Spitzen schlank.
- Bei Warzenschwein und Wildschwein liegen die Hauer seitlich am Maul. Sie treten in einem Bogen aus einer dicken, dunklen Basis aus. Am Flusspferdschädel laufen die hellen und dunklen Längsrillen bis in die Biegung. An den Mahlflächen des Walrosses sieht man glattere, abgerundete Kanten.
- Beim Krokodil überdeckt ein schweres Oberlid den oberen Irisrand. Am unteren Lid sitzt nur ein schmaler Feuchtigkeitsfilm. Man sieht eine dunkle Einfassung, einen gesprenkelten goldenen Innenraum und eine schmale senkrechte Pupille. Beim Chamäleon werden die Schuppen zum Lid hin kleiner.
- Die Zähne sind unterschiedlich lang und stehen mit Abstand zueinander. Beim geöffneten Krokodilmaul ist das Zahnfleisch am Rand dicker und heller. Im Inneren ist die Oberfläche weich, feucht und feiner gefaltet. Am Hals liegen die groben Hautfelder in versetzten Reihen mit schmalen Falten dazwischen.

## Was die Anleitungen am Kopf verändert haben

1. **Kreaturen für Spiele.** Aus den [Grundformen](https://marmoset.co/posts/real-time-character-design-creation-and-presentation-breakdown/) und dem [Aufbau entlang von Kurven](https://80.lv/articles/creating-a-procedural-forest-creature-in-houdini-blender) habe ich die Trennung von Umriss und Feinarbeit übernommen. Vier ungleich hohe Wülste staffeln die Stirn und die Ansätze von Hauern und Fächern folgen direkt den Ausschnitten im Kopf.
2. **Chitin und Horn.** Nach der [Erklärung zur Rauheit](https://marmoset.co/posts/basic-theory-of-physically-based-rendering/) bestimme ich über die Breite der Reflexe, wie trocken die Schale und wie blank die beanspruchten Stellen wirken. Die Kalkkruste bleibt stumpf, an der Innenkante des Hauers nehmen die Riefen in Richtung Spitze ab und der Reflex wird enger.
3. **Augentiefe.** Aus der [Augenanleitung](https://marmoset.co/posts/how-to-create-realistic-hair-peach-fuzz-and-eyes/) habe ich die Trennung von Irisrelief und glattem Lichtreflex übernommen. Der innere Bereich der gewölbten Linse ist abgesenkt, der Rand des Oberlids wirft Schatten und eine dünne Glanzschicht fängt das Waldlicht auf, eine eigene brechende Hornhaut fehlt.
4. **Zähne und Zahnfleisch.** Der [Aufbau des Zahnfleischs](https://www.kenhub.com/en/library/anatomy/gingiva) zeigt einen schmalen Saum um den Zahnhals. Ich habe ihn um jeden Ansatz gewölbt, den Saum feuchter gemacht und die Länge und Neigung der Zähne nach den Krokodilfotos variiert.
5. **Übertragung ins Spielnetz.** Die [Backanleitung](https://marmoset.co/posts/toolbag-baking-tutorial/) erklärt, warum sich die Ausrichtung der Normalen zwischen Backen und Anzeige decken muss. Dazu verwende ich das endgültig triangulierte Netz mit MikkTSpace, prüfe beim Rücklesen auch Tangenten und Vorzeichen und erweitere die Karten sechs Pixel über die Inselränder.
6. **Details in Unreal.** Wie in [Epics Anleitung](https://dev.epicgames.com/documentation/en-us/unreal-engine/adding-detail-textures-to-unreal-engine-materials) lassen sich Maßstab und Stärke der feinen Struktur getrennt anpassen. Die gemeinsamen Höhenkarten werden in der Ruhepose über drei Achsen projiziert und als [Höhenänderung](https://dev.epicgames.com/documentation/en-us/unreal-engine/bump-mapping-without-tangent-space-in-unreal-engine) auf die gebackene Normale gelegt, die Linse bleibt frei davon.

Das Material wurde in Cycles geprüft. Die Werte für Unreal sind eine Vorgabe für den Einbau, noch kein Test im Spiel.

## Bildprüfung je Bereich

| Naturfoto | Kopf 06 | Verbleibende Schwäche |
| --- | --- | --- |
| **Panzer** · Beim [Hirschkäfer](https://commons.wikimedia.org/wiki/File:Lucanus_cervus.jpg) geht der breite Schimmer des Schildes an den Kanten in kleine Glanzstellen über. | Die Stirn ist kalkig und matt. Aufgeworfene Ränder und unvollständige Wachstumsringe laufen über die Braue. | Die Vorderpartie verjüngt sich noch sehr gleichmäßig. |
| **Bruchkante** · [Austern](https://en.wikipedia.org/wiki/Pacific_oyster) verlieren Lagen in verschiedenen Tiefen. | Die Ausbrüche verschieben die Kontur der Braue auch im grauen Spielnetz. Kleinere Splitter stammen aus dem Hochmodell. | Die steilste Kerbe wird im Spielnetz weicher. Freistehende hauchdünne Splitter fehlen. |
| **Haut** · Zwischen den großen [Schuppen](https://commons.wikimedia.org/wiki/File:Marsh_Mugger_Close-ups_%2821274413728%29.jpg) liegen kleine Felder und bewegliche Falten. | Die Haut wirft am Hals Falten, die Schuppen werden zum Lid enger. | An der Schläfe sind die Felder gleichförmiger und weniger erhaben als beim Krokodil. |
| **Auge** · Das [Krokodilauge](https://commons.wikimedia.org/wiki/File:A_crocodiles_eye_%287825799462%29.jpg) hat eine gesprenkelte Iris unter einem schweren Lid. | Das Oberlid überdacht die goldene Iris, am Rand sitzt ein schmaler feuchter Saum. Die beiden kleineren Augen gehören zum eigenen Entwurf. | Die Iris ist kräftiger und radialer gemustert. Die kleinen Augen haben im Spielnetz weniger runde Ränder. |
| **Hauer** · Am [Flusspferdschädel](https://commons.wikimedia.org/wiki/File:Hippo_skull_dark.jpg) folgen Rillen der Biegung, die Arbeitsflächen sind heller. | Der dunkle Ansatz geht über eine gewellte Einschnürung in altes Elfenbein über. Zur Spitze hin nimmt die Rauheit ab. | Der Innenbogen ist gleichmäßiger abgenutzt als ein echter Hauer. |
| **Maul** · Beim [geöffneten Krokodilmaul](https://commons.wikimedia.org/wiki/File:Crocodylus_siamensis_%28head%2C_mouth_open%2C_in_zoo%29.jpg) sind die Zahnabstände und -längen ungleich. | 18 Zähne haben eigene Ansätze, feuchte Kragen und unterschiedlich lange Spitzen. Zunge und Gaumen haben getrennte Werkstoffe. | Die Zahnhälse sind vergleichsweise breit. Der Biss ist nur in offener Haltung geprüft. |
| **Bernstein** · [Rohbernstein](https://commons.wikimedia.org/wiki/File:Amber_Bernstein_many_stones.jpg) zeigt trübe Krusten neben klaren goldenen Stellen. | Nur die goldene Iris und die geäderten Fächer greifen diese Farbe auf. | Am Kopf sitzt kein separates Bernsteinorgan. Die Lichtdurchlässigkeit des Bernsteins am Körper lässt sich hier nicht beurteilen. |

## Prüfdaten

- Der Importordner belegt 20.603.097 Byte mit beiden JSON-Dateien. Davon entfallen 2.280.108 Byte auf das FBX und 18.314.229 auf die fünf PNGs. Das ist die Größe vor dem Packen in Unreal. Die wieder geöffnete lokale Arbeitsdatei mit 70 Netzobjekten, zwei Detailkarten und dem Waldlicht belegt 358.524.994 Byte.

- Öffnung am Hals bei X = 42 cm. Gesamtausdehnung mit Fächern und Hauern in X, Y, Z nach dem Rückimport 77,112 × 123,103 × 81,876 cm. Der Kopf hat 11.392.680 Dreiecke im Hochmodell. Die Spielfassung hat 79.620 Dreiecke und 39.926 Punkte.
- [Importordner](../../art-source/export/enemies/RunnerHead06/) mit FBX, drei 2048er-Karten und zwei wiederverwendbaren 512er-Höhenkarten. Die neun [Materialplätze](../../art-source/export/enemies/RunnerHead06/materials.json) belegen eigene Bereiche im selben Atlas. Farbe in sRGB, Normalen linear mit +Y, beim Import nach Unreal Grün einmal umkehren. Die vier linearen Kanäle der ARCT-Karte tragen Umgebungsabschattung, Rauheit, Krümmung und Dicke. Abschattung und Schatten sind nicht in die Grundfarbe eingerechnet.
- [Rückimport](../../art-source/export/enemies/RunnerHead06/check.json) mit identischen Positionen, UVs und Materialindizes. Größte Vektorabweichung bei Normalen 0,0000011, bei Tangenten 0,0000123, kein Vorzeichenwechsel. Keine gefalteten oder flachen UV-Dreiecke. 2.756.459 belegte Pixelmitten ergeben 65,72 Prozent, keine doppelte Belegung an diesen Stichproben.
- Das Verhältnis der beiden Streckungen liegt für 95 Prozent der Fläche bei höchstens 1,32 und für 99 Prozent bei höchstens 1,68. 49 Dreiecke auf rund 0,04 Prozent der Fläche liegen über 3. Der höchste Wert 8,94 sitzt an der steilen Braue, ein weiterer lokaler Ausreißer sitzt an der Hauerspitze.
- Die Prüfung des Hochmodells vergleicht Flächen gegeneinander und mit sich selbst. Dreiecke mit gemeinsamen Eckpunkten innerhalb von 0,00012 cm sind davon ausgenommen. Keine gefundenen Schnitte in der festen Pose. Am verschweißten FBX keine Schnitte, umgedrehten Flächen oder offenen Kanten außer den 230 am Hals. Kein Skelett, kein Bewegungs- oder Bodentest und kein Einbau in Unreal.

## Nachbau und Sicherung

Alle Skripte liegen in [art-source/enemies](../../art-source/enemies/). Die Arbeitsordner runner04, runner05 und runner06 liegen nebeneinander außerhalb der versionierten Exporte. Das erste Skriptargument ist jeweils das Arbeitsverzeichnis runner06, in Blender nach dem Argumenttrenner. Die lokalen Sicherungen sind in der [Übergabe](uebergabe.md) verzeichnet. Schwere Blender-Läufe nutzen die gemeinsame Rechnersperre, niedrige Priorität und fünf Rechenthreads.

1. Die zehn [Eingaben](../../art-source/enemies/scans05.json) mit ihren Schlüsseln als Dateinamen unter runner05 ablegen. Bei Leather037 nur das angegebene Archivmitglied verwenden. [head06.py](../../art-source/enemies/head06.py) mit Faktor 12 prüft die Eingaben und erzeugt die Flächen. [grid06.py](../../art-source/enemies/grid06.py) verbindet die Randprofile und liest für das Spielnetz jede zwölfte Reihe und Spalte.
2. [check06.py](../../art-source/enemies/check06.py) in Blender 5.3.1 einmal ohne Zusatz und einmal mit `high` laufen lassen. Beide Prüfungen müssen null Kontakte melden. [unwrap06.py](../../art-source/enemies/unwrap06.py) mit `slim` berechnet die UVs. [export06.py](../../art-source/enemies/export06.py) verschweißt die gemeinsamen Randpunkte, schreibt das FBX und prüft es nach dem Rückimport.
3. [probe03.cpp](../../art-source/enemies/probe03.cpp) und [transfer06.cpp](../../art-source/enemies/transfer06.cpp) gemeinsam als dynamische Bibliothek bake.so unter runner06 übersetzen, mit GCC, Positionsunabhängigkeit, OpenMP und Embree 4. [bake06.py](../../art-source/enemies/bake06.py) überträgt die hochaufgelösten Felder über die zugehörigen Flächendreiecke. Pro belegter Pixelmitte prüfen 24 Strahlen die Abschattung und fünf die Dicke bis 16 cm.
4. [look06.py](../../art-source/enemies/look06.py) erhält in Blender nacheinander `04 color 200 50`, `high save color gray 200 50`, `game color gray 200 50`, `game color 60` und `game wire 200`. Für den alten Vergleich wird Runner04.blend mit den damaligen Körperkarten und dem Unterordner 2048 gebraucht. Die Option save packt die Bilddaten in die lokale Datei Head06.blend. [proofs06.py](../../art-source/enemies/proofs06.py) prüft Karten, Belegung und Ergebnisse und schreibt die Tafeln.

## Wie viel Form bleibt erhalten?

Für jeden geprüften Punkt des Hochmodells wurde der Abstand zu den beiden zugehörigen Spielflächen gemessen. Ab 1,9 mm kamen bis zu 24 benachbarte Zellen der gleichen Fläche hinzu. Die Werte sind obere Schranken für den Abstand zum Netz. Sie gelten für die abgetasteten Bereiche, ohne Abschlusskappen und ausgeschnittene Zellen. Die Messung erfolgt ohne Texturen und ohne Gewichtung nach Fläche.

| Bereich | 95 Prozent der Messpunkte innerhalb von | Größter Messwert |
| --- | ---: | ---: |
| Stirn | 1,48 mm | 9,24 mm |
| Braue | 1,66 mm | 13,80 mm |
| Schläfe mit Augen | 1,55 mm | 7,78 mm |
| Hauer | 0,85 mm | 3,82 mm |
| Zahnfleisch oben | 1,20 mm | 2,74 mm |
| Zunge | 1,58 mm | 3,67 mm |

Auf zwei Meter bleiben Silhouette, Lidschatten und die Unterbrechungen der Plattenkante gut erkennbar. Aus 50 cm werden die feinsten Lamellen weicher und der schmale Glanz am Rand der Pupille verschiebt sich. Am meisten Form geht lokal an der Braue verloren. An den scharfen Ausbrüchen gibt die Normale die Lichtänderung der Bruchwand wieder, aber die kleinsten Überhänge verändern den Umriss im Spielnetz weniger.
