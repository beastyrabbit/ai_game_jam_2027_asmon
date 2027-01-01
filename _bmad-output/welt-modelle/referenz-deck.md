# Schutzwand und Dachkante · Sichtprobe

## Dritte Sichtprobe · Werkstoffe und Gebrauchsspuren

[Spielersicht auf Deck und Quartier](pruefbilder/hoch-werkstoffe.webp) · [Nahaufnahme von Lampe und Wand](pruefbilder/nah-werkstoffe.webp) · [Messwerte](messwerte-werkstoffe.json)

Links steht die matte Fassung aus 8fd45ae, rechts die neue Probe. Kamera, Geometrie, Beleuchtung und Belichtung sind gleich. Das Deckbild in der ersten Tafel ist auf beiden Seiten von 1536 auf 1440 Pixel Breite verkleinert. Die Modelle und Materialien für das Spiel bleiben bis zur Freigabe unverändert.

- Das bisherige Stahlmuster lag selbst auf Gummi und Geröll. Nun haben Gummi, Rost, Stein, Zink, Lack und Stahl je eine eigene Struktur. Unterschiedliche Lackfarben teilen sich die Beschichtung. Korb und Ringe an der Lampe haben eigene Farben und verwenden gemeinsam das Relief und den Verschleiß entlang der Kontaktstellen. Die Lichtquelle ist unverändert.
- Die Wartungsklappe trägt Rostspuren unter den vier Schrauben. Am gelben Hebel sitzen zwei geprägte Pfeile und Abrieb am Rand. Die glatten und geriffelten Bodenplatten teilen sich die Lage der Befestigungen. Riffel und Kratzer beeinflussen auch die Lichtreflexion.
- Alle 24 Bodenfelder im Quartier behalten ihre Steinstruktur. Eine zusätzliche Karte markiert den Weg von der Tür zwischen die Betten, Staub an den Fugen, Stiefelspuren und Kratzer an den Bänken. Die Rauheit liegt zwischen 0,73 und 0,96, der Metallanteil bei null. Die Decken und die Schwelle bleiben unverändert. Im gleichen Kontrollausschnitt wie bei der zweiten Probe bleibt der mittlere Grauwert (Median) bei 58. Das 95. Perzentil steigt von 78 auf 93, da der abgelaufene Stein heller ist.
- Die 43 Deckkarten verteilen sich auf drei mit 2048², neun mit 1024², fünfzehn mit 512² und sechzehn mit 256² Pixeln. Die Arbeitsmaske Damage ist darin nicht enthalten. Die Karte für das Quartier misst 1024 × 2048 Pixel. Mehr Materialien können zusätzliche Zeichenaufrufe verursachen. Die tatsächliche Paketgröße und 60 Bilder pro Sekunde sind in Unreal noch offen.

| Messung | Matte Probe | Neue Probe |
| --- | ---: | ---: |
| Deckkarten mit kleineren Auflösungen, geschätzt | 40,55–48,93 MB | 30,15–36,00 MB |
| Neue Karte im Quartier, geschätzt | – | 2,80 MB |
| Beide zusammen, geschätzt | 40,55–48,93 MB | 32,94–38,80 MB |
| Bestehende Welt mit Musterteilen und allen Karten, geschätzt | 85,08–143,38 MB | 76,72–131,21 MB |

Die Messung verwendet dieselben Annahmen wie die erste Probe. Bereits verwendete Steinkarten zählen nur einmal. Das Ziel von 90 MB ohne Pflanzen bleibt unsicher. Alle 13 Modelle im Testexport ergeben 11.194.044 Bytes FBX und wie vorher 363.114 Dreiecke über alle drei Stufen. Die 63 Platzierungen ergeben 764.286 / 190.052 / 44.908 Dreiecke. Die Deckbilder als PNG einschließlich Arbeitsmaske belegen 47.949.549 Bytes, die zusätzliche Bodenkarte 3.976.457 Bytes. Die Prüfung umfasst die Rückleseprobe der FBX-Dateien, die Zuordnung aller Karten und die Auswahl der 24 Bodenfelder.

### Neue Probe nachbauen

Im getrennten Arbeitsordner zuerst die Eingaben, die Pressform und die 1K-Fotos nach den Anleitungen unten bereitstellen. Für den Vergleich die Aufnahmen von 8fd45ae unter `before/` als `bank-new.png`, `side-new.png`, `eye-new.png` und `quartier.png` ablegen. Die älteren Abschnitte beschreiben jeweils ihre damaligen Skriptstände, ce2d144 für die erste und 8fd45ae für die zweite Probe.

```sh
art-source/world/reference/run.sh surfaces "$REF"
```

```sh
art-source/world/reference/run.sh wear "$REF"
```

```sh
art-source/world/reference/run.sh rooms "$REF/after" "$REF" quartier
```

```sh
art-source/world/reference/run.sh scene "$REF" "$REF" 1536 20 bank-new side-new eye-new export
```

```sh
art-source/world/reference/run.sh compare "$REF" "$REF" detail
```

Die Zuordnung der Deckkarten steht in `material.json` im Arbeitsordner. Die Probe multipliziert die Grundfarbe mit dem roten Kanal der ORM-Karte. `after/descent/quarters.json` enthält die Auswahl der Bodenfelder und die Umrechnung von Weltkoordinaten in Zentimetern auf die Bildfläche für Unreal. Die RGB-Kanäle der Karte `Wear.png` linear lesen, verdoppeln und mit der Steinfarbe multiplizieren. Der Alphakanal enthält die Rauheit und steuert keine Transparenz.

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
