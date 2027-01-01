# Schutzwand und Dachkante · Sichtprobe

## Zweite Sichtprobe · trockene Oberflächen

[Schutzkorb und Deck](pruefbilder/nah-material-lampe.webp) · [Quartier und Hof](pruefbilder/hoch-material-quartier.webp)

Links steht die bisherige Fassung aus ce2d144, rechts die gleiche Szene mit überarbeiteten Materialien. Geometrie, Kamera, Lichtquellen und Belichtung sind je Paar identisch. Am Deck gilt weiterhin der neutrale Himmel der ersten Probe. In den Räumen gilt die ursprüngliche Beleuchtung mit 14 Abtastungen und der bisherigen Farbkurve. Die Änderungen stecken in den Skripten. Die Spielmodelle, die gespeicherten Blender-Dateien und der bestehende Export bleiben bis zur Freigabe unverändert.

- Stein hatte 19 Prozent Metallanteil und eine Rauheit von 0,26. Jetzt sind es null Prozent und 0,84. Auch die Unterseite derselben Platte an der Quartierdecke ist matt. Das betrifft ebenfalls die Halle, die Schleuse und den Hof.
- Der Zinkrand an der Lampe hatte die Glätte polierten Metalls. Die mittlere Rauheit (Median) steigt von 0,37 auf 0,71. Das Zink ist dunkler, Lichtfarbe und Leuchtstärke bleiben gleich. Lack, Gummi und Rost an den neuen Wänden haben keinen Metallanteil. Die freiliegenden Kanten des gepressten Blechs behalten ihren eigenen Glanz.
- Bei den bisherigen Stahl-, Lack- und Emailleflächen fiel die Rauheit stellenweise bis auf null. Die drei Karten liegen jetzt überall über 0,61. Farb- und Reliefbilder bleiben erhalten. Glas, Wasser, Öl und die feuchten Oberflächen im Nest behalten ihre eigenen Werte.
- Zur Kontrolle dient der freie Gang im Quartier. Im Bildausschnitt von (710, 515) bis ausschließlich (1210, 775) bei 1440 × 810 Pixeln fällt das 95. Perzentil der Grauwerte von 172 auf 78, der Median steigt von 53 auf 58. Die hellen Streifen sind schwächer, während der Boden insgesamt lesbar bleibt. Die Messung gilt für das Blender-Bild. Ein Test im Spiel ist noch offen.

Für den Nachbau zuerst die unten beschriebenen Deckbilder erzeugen. Die ursprünglichen Aufnahmen von ce2d144 vor dem neuen Lauf unter `before/` sichern. Die 1K-Fotos sind in [KI und Assets](ki-und-assets.md#oberflächen-neu-berechnen) beschrieben. `FOTOS` bezeichnet den Ordner mit den ursprünglichen 1K-Fotos, `REF` den separaten Arbeitsordner. Die Raumprobe schreibt die Materialien für alle neun Baukästen und Kontrollbilder nach `after/`. Für die Vergleichstafeln liegen auch die alten Raumaufnahmen unter `before/`.

```sh
python3 art-source/world/photos.py "$FOTOS" "$REF/after/fotos"
```

```sh
art-source/world/reference/run.sh rooms "$REF/after" "$REF"
```

```sh
art-source/world/reference/run.sh compare "$REF" "$REF" matt
```

Die neue Arbeitsfassung belegt 62.699.093 Bytes für die PNG-Dateien der Deckprobe einschließlich Arbeitsmaske. Die elf im Spiel benötigten Karten haben dieselben Auflösungen und Kanalzahlen wie zuvor. Der geschätzte Speicherbedarf bleibt gleich.

## Erste Sichtprobe · Konstruktion

Die beiden Bilder vergleichen den Stand 3a31fdb links mit dem Entwurf rechts. Oben liegt der vordere Rand von Soft Landing, unten die zwölf Meter lange Südbrüstung auf dem Dach. Beide Ansichten sind Ausschnitte. Das umliegende Gelände ist nur teilweise geladen. Die Freigabe für die Übertragung ins Spiel steht aus.

[Spielersicht](pruefbilder/hoch-vergleich-deck.webp) · [Nahaufnahme](pruefbilder/nah-vergleich-deck.webp) · [Messwerte](messwerte-referenz-deck.json) · [Quellen](ki-und-assets.md#referenz-landedeck-und-brustwehr--01012027)

## Was man vergleicht

- Der Blick beginnt 1,65 m über dem Deck. Gleiche Kamera, Sonne, Belichtung und Pflanzen pro Bildpaar. Cycles, physikalischer Himmel mit Mehrfachstreuung, Sonnenhöhe 27°, AgX ohne zusätzlichen Look, Belichtung −1,68, 20 Abtastungen und Entrauschen. Keine nachträgliche Farbkorrektur.
- Drei vier Meter breite Wände an den ursprünglichen Positionen. Je zwei gedrückte Bleche mit zwölf Millimetern Stärke, Dichtungen, Scharnieren, Spannern, gelagerten Stützen und rückwärtigen Streben. Dellen, schräg angeschweißte Ersatzbleche und Feldnummern variieren. Die Korblampe mit Anschluss am Pfosten von 07 und fünf kleine Schuttgruppen sind neue Details.
- Für den Maßstab steht eine zusätzliche Kiste in beiden Hälften bei (−30,43 / 191,58 / 8) m in Blender. Die Kisten im Spiel bleiben hinten. Kabel, Stützen, Platten, Bodenlicht und Ranken übernehmen ihre Positionen aus der Aufstellung. Der sichtbare Dachboden bleibt grau.
- Die alte Brüstung stammt aus dem grauen Raumplan. Vierzehn Felder aus den beiden 86-cm-Entwürfen teilen sich die zwölf Meter. Pro Feld 85,71 cm Teilung und 33,25 cm Sockel. Die Oberkante liegt einen Meter über dem Boden. Vier Korbleuchten ragen weitere 20 cm hoch. Die durchgehende Kollisionsform bleibt bestehen.
- Bei der ersten Probe schaute unter einer Delle das Trägerblech hervor. Jetzt liegt es weiter zurück. Beim Vereinfachen der Nahstufe bleiben die Gitter der gepressten Vorderseiten erhalten, damit die Sicken gerade bleiben. Eine graue Materialübersteuerung dient zur Prüfung der Form unabhängig vom Lack.

## Größe und Grenzen

Die 13 getrennt gemessenen Modelle ergeben 63 Platzierungen. Bei der Zählung bleiben die alte Kulisse und Pflanzen außen vor. Die Dreiecke aller drei Stufen zählen für die Ablage, im Bild jeweils nur die gewählte Stufe. Die [Einzelwerte](messwerte-referenz-deck.json) stammen vom Testexport in einen getrennten Ordner.

| Messung | Ergebnis |
| --- | ---: |
| Schutzwände 07 bis 09 in der Nahstufe | 63.780 / 51.760 / 51.436 Dreiecke |
| 63 Platzierungen jeweils nah / mittel / fern | 764.286 / 190.052 / 44.908 Dreiecke |
| 13 Modelle einschließlich aller Stufen | 363.114 Dreiecke |
| Probeexport FBX | 11,15 MB |
| PNG einschließlich 3,70 MB Arbeitsmaske | 63,61 MB |
| Reine Materialdaten im Spiel einschließlich kleinerer Auflösungen | 40,55–48,93 MB |
| Schätzung nur für die Musterteile | 51,0–74,4 MB |
| Bestehende Welt mit diesen Teilen statt der sechs bisherigen Modelle | 85,1–143,4 MB |
| 160 Modelle mit der durchschnittlichen Dichte des Musters und einem gemeinsamen Kartensatz | 123,3–251,8 MB |

Die letzte Zeile ist eine Rechenprobe. Sie enthält nur einen Satz neuer Oberflächen für alle 160 Modelle. Die vorletzte Zeile behält dagegen alle bisherigen Oberflächen und ersetzt 34.340 der 1.113.808 bisherigen Dreiecke durch die Musterteile. Grundlage wie in `budget.py` sind BC1 oder BC7 für Farbe, 16 Bytes je 4×4-Block für die übrigen Karten, 16–36 Bytes je Dreieck und 10–20 Prozent Zuschlag. Alle Größen in dezimalen MB, ohne Pflanzen, graue Testgeometrie und Verpackung des Gesamtspiels.

**Das Ziel von 90 MB für die Welt ohne Pflanzen ist gefährdet.** Der Großteil der Kosten dieses Ausschnitts entfällt auf Oberflächen. Bei einer Freigabe zuerst die Beschläge und Gerippe gemeinsam verwenden, die Nummern zusammenfassen und die bisherigen Stahl- und Lackkarten beim Austausch ablösen. Wie viel davon im fertigen Paket verbleibt und ob 60 Bilder pro Sekunde erreicht werden, muss Unreal zeigen.

## Nachbau und Materialzuordnung

Die Skripte in `art-source/world/reference/` laufen mit Blender 5.3.1 und dem System-Python mit NumPy und Pillow. Die folgenden Einzelaufrufe verwenden dasselbe leere Arbeitsverzeichnis außerhalb des Projekts. Die Variable `REF` bezeichnet dessen absoluten Pfad. Aus dem Projektstamm starten.

```sh
art-source/world/reference/run.sh inputs "$REF"
```

```sh
art-source/world/reference/run.sh press "$REF"
```

```sh
art-source/world/reference/run.sh surfaces "$REF"
```

```sh
art-source/world/reference/run.sh scene "$REF" "$REF" 1536 20 side-new eye-new rail-new bank-new side-old eye-old rail-old bank-old side-gray eye-gray rail-gray export
```

```sh
art-source/world/reference/run.sh compare "$REF" "$REF" side
```

- `inputs.py` prüft die gelisteten CC0-Dateien mit SHA-256. Die interne Brüstung kommt aus 92c30bd, Pflanzen und Bildatlas aus 3cf786c über Git LFS. Das zweite Verzeichnis bei `scene` kann alternativ auf eine schon vorhandene Pflanzenbibliothek zeigen.
- Die Pressform besteht aus 2.097.152 Dreiecken. Cycles überträgt das Relief auf zwei Dreiecke. Das Ergebnis wird auf die gebogenen Bleche gelegt. Die Stahloberfläche wiederholt sich alle 1,62 m. Pressung und Verschleiß folgen den lokalen Koordinaten der Bleche. Die vier Kanäle von `Damage.png` enthalten Kantenabrieb, Rost, Wasserläufer und Bodenschlamm. Die Effekte sind bereits eingerechnet.
- Acht Karten in 2048² für das Spiel, dazu drei Nummernmasken in 1024². `material.json` im Arbeitsordner nennt die Zuordnung pro Material. Farbe in sRGB mit linearem Farbfaktor, Normalen im Tangentenraum mit positiver grüner Achse für Blender. Für Unreal den Grünkanal einmal drehen. ORM linear mit Verschattung in Rot, Rauheit in Grün und Metallanteil in Blau. Rauheitsversatz addieren und Metallfaktor multiplizieren. Die Nummern verwenden einen Deckkraftausschnitt.
- Die Probe schreibt die drei Varianten unter demselben Namen `SM_Landing_Schutzwand` in getrennte Verzeichnisse. Eine gemeinsame Zieldatei würde die Varianten überschreiben. Die Auswahl der Varianten im Spiel bleibt bis zur Freigabe offen. Die acht Ersatzteile einschließlich der drei Varianten behalten die Außenmaße und die originalen Kollisionskörper. Die neuen Aufsätze, Dachfelder und Steinchen haben keine eigene Kollision.
- Der Test liest die FBX-Dateien erneut und prüft Einheit, Hochachse, Gruppierung der drei Stufen, UV-Koordinaten, Normalen und alle Punkte der Kollisionskörper. Die beiden vereinfachten Stufen sind automatisch erzeugt. Bei Wiederholungen mit unterschiedlicher Kernzahl wichen die Summen der vereinfachten Stufen um einzelne Dreiecke und die FBX-Größen leicht ab. Ihr Wechsel im Spiel, der Materialimport und die Laufzeitmessung sind offen.
