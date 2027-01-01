# Down Comes Heaven · Einbau der Welt in Unreal

Alle Pfade in der Tabelle beginnen unter [art-source/export/world](../../art-source/export/world/). Die Maße in den Listen sind bereits Unreal-Zentimeter, +X ist Osten, −Y Norden, +Z oben. Der Nullpunkt liegt in der Hofmitte. Die Winkel sind Grad. Für jede Instanz zuerst den lokalen Maßstab `scale` oder [1, 1, 1] anwenden, dann Pitch, Yaw und Roll als Unreal-Rotation und die Position `cm`. Die Y-Achse ist bereits gespiegelt.

## Ladereihenfolge und Kollision

| Wann | Liste | Vorgehen |
| --- | --- | --- |
| Testszene | [graybox/graybox.json](../../art-source/export/world/graybox/graybox.json) | Einmal die 771 Körper aus `boxes` mit Mittelpunkt `center`, voller Größe `size`, `yaw` und `pitch` anlegen. Alternativ die 57 grauen FBX am Weltursprung verwenden. Die Spielpunkte stehen in `markers`. |
| Start | [landing/szene.json](../../art-source/export/world/landing/szene.json) | Deck, Kapsel, Zufahrt, Vorplatz, Spitzen und Eingangshalle sichtbar setzen. Graue Modelle dieser Bereiche ausblenden und ihre Kollision behalten. Den geschlossenen Block `aussen_kapsel` entfernen. Kapsel und gefallene Luke bekommen eigene Hüllen. |
| Bereits aus der Luke sichtbar | [bastion/szene.json](../../art-source/export/world/bastion/szene.json) | Zusätzlich einmal Mauer, Turm, Außenhof und Altersspuren am Eingang setzen. `context` verweist auf den schon geladenen Start. Nur die 20 niedrigen Deckungen bekommen eigene Hüllen. Graue Böden, Mauern, Umgang und Sperren übernehmen den Rest. |
| An der Zufahrt | [raeumer/raeumer.json](../../art-source/export/world/raeumer/raeumer.json) und Pflanzenpaket A1 | Die beiden Gruppen aus `landing.assemblies` relativ zu ihrem Marker aufbauen. Die Grube ausnehmen, siehe unten. |
| Erster Besuch | [zustaende/ruine.json](../../art-source/export/world/zustaende/ruine.json) | Die Körper von `raum4_innenhof` durch den vollständigen Hof mit seinen einfachen Kollisionsformen ersetzen. Die drei benannten Türsperren separat schalten. |
| Westlich des Hofs | [descent/szene.json](../../art-source/export/world/descent/szene.json) | Halle, Quartier, Rückweg, Schleuse und Schacht verkleiden. Die grauen Körper bleiben unsichtbar wirksam. Nur Betten, Tische, Depots und Spinde erhalten zusätzliche Hüllen. Schleuse und Schacht dürfen vor dem Bodenbruch verborgen bleiben. |
| Besetzter und ausgebauter Hof | [zustaende/vorposten.json](../../art-source/export/world/zustaende/vorposten.json) → [zustaende/fertig.json](../../art-source/export/world/zustaende/fertig.json) | Jeweils die bisherige Hofliste einschließlich Kollision und Lichtern vollständig austauschen. Nur eine der drei Listen gleichzeitig verwenden. Die Maschinenzeit weiterlaufen lassen. |
| Nach dem Gang mit Wandbild | [brut/hoehle.json](../../art-source/export/world/brut/hoehle.json) | `nest6_hoehle` durch die Höhle mit ihren Hüllen ersetzen. Gang, Wandbild, Aufzug und seine Sperren behalten. Die drei letzten Eier beim Entfernen mit `nest_letzte_eier` synchronisieren. |

**Für alle drei szene.json** gilt die Unterscheidung zwischen sichtbarer Form und Spielkollision. Nur bei `useUCX: true` die einfachen FBX-Hüllen aktivieren. `replaceCollision` benennt die zu entfernenden grauen Körper. Bei den Hof-, Höhlen- und Räumerlisten die FBX-Hüllen verwenden und `nonBlocking` ausnehmen. Bei gesperrten Türen mit eigener grauer Sperre reicht deren Kollision. Alle Teile mit `hidden` zunächst ausblenden. Die Werte unter `views` dienen nur den Bildern. `teile.json` und `hochkultur/hof.json` sind Vergleichsaufstellungen und würden Modelle verdoppeln.

**Graue Bereiche für den Importtest behalten.** Das betrifft den Raum mit Licht, den Gang und die beiden Hofzugänge, den Gang mit Wandbild, die Aufzugkabine, das Dach und die äußere Kuppel, soweit sie noch keine sichtbare Entsprechung haben. Die Außenflächen liegen teils unter den Räumen. Beim Austausch eines Raums seine getrennten Anschlusszonen und Sperren erhalten.

Die 12 m breite Südbrüstung auf dem Dach bei `aussen_dach`, Mittelpunkt [0, 2390, 2450], nur im Bild ausblenden. Die Kollision bleibt stehen. Die 32 Einzelteile dafür stehen schon in der Startliste. Die drei Schutzwandvarianten verwenden dieselben Hüllen. Die hellen verwitterten Metallteile verwenden `M_Altweiss`, Papier und Geschirr bleiben getrennt.

## Auslöser und Bewegung

1. **Landung.** Der Spieler startet bei [−3800, −21200, 800]. Die Luke steht in der Liste bereits in Endlage. Vor dem Aufschlag den ersten Wert aus `hatch.keys` setzen, ab dem Aufschlag die 39 Zeitpunkte in Sekunden interpolieren. Erst in Endlage die liegende Kollision einschalten. `effects` enthält Ansätze für Dampf und Ruß. Den Schalter `uhrfeder` nach Aufnahme ausblenden.
2. **A1.** Aus jam/pflanzen 3cf786c die acht Einträge in `art-source/export/plants/A1/A1.json` verwenden. `SM_A1_Grube` genau einmal mit der Weltposition und Hangneigung aus `a1Fixed` einsetzen. Beim Schub bleibt sie stehen. Teller, Stamm, Krone und Äste folgen dem Schild um `a1PushCm` nach Westen. Der Räumer bewegt Ketten, Arme, Schild und Zettel gemäß [Räumer](raeumer.md). Kettenglieder und Zettel bleiben ohne Kollision.
3. **Einlass.** Die äußeren Tore aus `outside.outerGates` steuern. Nur `tor_nord` beginnt offen. Die beiden Flügel können aus `openCm` nach `cm` fahren. Am hellen Hallentor nach `ritual.order` zuerst `zeichen`, dann `bolzen` einschalten. Die alte Schrift bleibt stehen. Nach H2 die Sperren aus `outside.openAfterH2` samt sichtbaren Flügeln öffnen.
4. **Hof.** Die drei `SM_Hoch_Tuer` bei [2235, 0, 0], [0, 2235, 0] und [1580.384, 1580.384, 600] gehören zu `sperre_osttor`, `sperre_suedtor` und `sperre_dach`. Letztere erst nach dem Boss öffnen. Ring innen −4°/s, außen +2,5714°/s, Spindel −0,5°/s um lokale Z gemäß `motion`. Die 76 Ranken mit `parentIndex` unter Beibehaltung der Weltlage am jeweiligen Ring befestigen. Alle Listenindizes beginnen bei null. `mountsCm`, `workplaces` und `floorPaint` gehören zum jeweiligen Hofzustand.
5. **Porter und Quartier.** `letzte_tuer` nach dem Sieg öffnen, `tuer_rueckweg` nur von innen. Beim späteren Einbruch `collapse` ausführen. Die Bodenplatte samt Kollision verschwindet, der Schalter `bruch` zeigt geneigte Stücke, Streben und Schutt. Die Rampe selbst bleibt. `schleusentor_oben` und `schleusentor_unten` sind in der Durchgangsansicht offen. Für die Schleuse die jeweilige Tür und graue Sperre gemeinsam schließen.
6. **Uhr und Welle.** `outside.ladder` nennt die beiden Anschlüsse der Leiter. Die vier Dreiergruppen in `clock.faces` verweisen auf Blatt, Minute und Stunde. Die Zeiger stehen schon auf 04:10 Uhr. Nach der Reparatur `uhrlicht` einschalten und `rateDegreesPerSecond` um die lokale Z-Achse addieren. Der Klöppel `glocke` schwingt mit 24° und 1,68 s Periodendauer. Für die drei Fronten ein, zwei oder drei Schläge auslösen. Ton und Ablauf kommen aus dem Spiel.
7. **Nest und Rückfahrt.** Im Schacht sind 12 Läufer, zwei Spucker und ein Hirte gesetzt. Für Wandwülste, Blasen und Harz gelten die Profile aus der [Höhle](nest.md). Den lokalen Maßstab je Achse mit der Pulsbewegung multiplizieren. Nach dem Sieg die letzten Eier entfernen und `lift.activate` beachten. Unten `openAtBottom` öffnen, nach dem Einsteigen schließen. Die Insassen und `movingZones` ohne Drehung um die Differenz zum ersten Punkt von `lift.path` bewegen. Oben `openAtTop` öffnen. Feste Sperren bleiben an den Haltestellen.

## Detailstufen und Licht

- Die Weltmodelle für den Nahbereich enthalten drei Stufen ab 0. Die Fernkulisse für H9 hat nur eine Stufe. Bei `lodDistanceCm` die überschrittenen Entfernungen zählen, mindestens `minLOD` der Instanz verwenden und auf die letzte vorhandene Stufe begrenzen. `minLOD: 1` überspringt also die teuerste Stufe auch aus der Nähe. Das gilt auch für zusammengesetzte Pflanzen. Ohne Entfernungsangaben gelten die normalen Modellwechsel. Wiederholte statische Modelle nach Modell, Material und Detailgrenze zusammenfassen. Schaltbare und bewegte Teile getrennt halten.
- Pflanzen über `plants.json` oder als einzelne `SM_P_`-Teile mit T_Wetland.png laden. Die ergänzende Umgebung aus `kern.json` ist ein eigenes Pflanzenpaket. Ihre Südhöhen sind vorläufig. Alle `material.json` verweisen auf gemeinsam verwendete Karten. Das gerichtete Tageslicht nur einmal setzen. Blender-Watt und die Leuchtstärken an die Belichtung des Spiels anpassen.

## Materialimport · gemeinsamer Stand

Die Materialnamen im FBX einschließlich Präfix mit dem Schlüssel in der jeweiligen `material.json` abgleichen. Dateipfade relativ zu dieser Liste auflösen. Instanzen mit gemeinsamen Grundmaterialien für deckende und ausgeschnittene Flächen nutzen. Masken über Texturparameter und neutrale Standardwerte binden. Keine eigene Shader-Variante pro Gebrauchsspur.

| Zuordnung | Daten für Unreal |
| --- | --- |
| `M_Bohle`, `M_Emaille`, `M_Blauemaille`, `M_Leinen`, `M_Leder` sowie alle Einträge mit `base` und `control` | UV0 × (4 / `repeatM`), wiederholen. `base` sRGB, linear mit `tintLinear` multiplizieren, gegebenenfalls `addLinear` addieren. `control` linear, Rot Höhe in `bumpM` mit `bumpStrength`, Grün Rauheit, Blau Metallanteil. Feste Werte `roughness` und `metallic` haben Vorrang. Bei fehlender Steuerkarte flaches Relief, Rauheit 0,8 und Metallanteil 0 als Rückfall. |
| `M_Stein` mit `wear` im Abstieg | Nur `SM_Hoch_Boden` an den 24 Positionen in `positionsCm`. Den Eintrag unter `descent` als lokale Ergänzung der Steininstanz lesen. Absolute Weltposition XY in cm × `uvScaleWorldCm` + `uvOffset`, beide Achsen begrenzen. `Wear.png` linear mit vier unabhängigen Kanälen. RGB × 2 multipliziert die Steinfarbe. Alpha ersetzt die Rauheit. Keine Transparenz. Bei fehlender Karte oder außerhalb der Auswahl Grundfarbe und Rauheit 0,84 beibehalten. Die Hofmarkierung bleibt unabhängig davon. |
| Deckbeschichtungen `Ref_*` mit `orm` | UV0 ohne weitere Skalierung, wiederholen. `base` sRGB × `colorLinear`, `normal` linear im Tangentenraum mit Grün einmal invertiert. `orm` linear, Rot Verschattung wie in der Probe mit der Farbe multiplizieren, Grün plus `roughnessOffset`, Blau × `metalFactor`. Auf 0 bis 1 begrenzen. Ersatzwerte für ORM sind `(1, 0.8, 0)`, für die Normale `(0.5, 0.5, 1)`. |
| `Ref_Mark7`, `Ref_Mark8`, `Ref_Mark9`, `Ref_Sodium` | Zahlen auf UV0, linearer Rotkanal von `mask`, ab 0,5 sichtbar. Ohne Maske die Zahl ausblenden. Bei der Leuchte `colorLinear` und `emission` übernehmen. |

Die bestehenden `map`-Einträge in Hochkultur behalten ihr bisheriges Format. `C_` bezeichnet Farbe, `H_` eine Steuerkarte. Die Materialdateien werden zwischen den Baukästen geteilt. Die Karten für Holz, Emaille, Papier, Leder, Gummi, Talg, Bronze, Gewebe und Chitin entstehen mit [stock.py](../../art-source/world/stock.py).

Die trockene Keramik verwendet Rauheit 0,83 und kein Metall. Bei stark gestreckten Wandteilen die UV-Skalierung je Flächenachse mit dem Instanzmaßstab ausgleichen. Die Beleuchtung braucht die [Einzellichter und das Einlesen nach W3](lichtquellen.md). Keine zusätzlichen Arbeitslichter im Hof setzen. In Unreal Tageslicht, Nebel und feste Belichtung zusammen prüfen.

## Kosten

**113.860.940 Bytes** liegen im Weltexport einschließlich grauer Testdateien und JSON. Davon entfallen 45.417.228 Bytes auf 173 Spiel-FBX, 2.541.180 auf graue FBX, 63.728.849 auf PNG und 2.173.683 auf JSON. Die Spielmodelle enthalten über alle drei Stufen zusammen 1.593.096 Dreiecke. Das gepackte Spiel ist für die Welt ohne Pflanzen auf **72,2–131,9 MB** geschätzt. Ziel sind höchstens 130 MB. Bildrate und Paketgröße sind in Unreal zu messen.

Die Tabelle zählt je Bereich die dort benötigten Welt-FBX einmal. Gemeinsame Dateien kommen in mehreren Zeilen vor. Die Dreiecke zählen alle Platzierungen einschließlich der direkt gesetzten Pflanzen und ausgeblendeten Teile, ohne Sichtfilter. Die drei Hofzustände sind Alternativen. Die externen A1-Baumteile und die zusätzliche Umgebung sind separat. Die [drei Fernziele für H9](dach.md) verwenden in jedem Abstand dieselbe einzige Stufe.

| Bereich | Platzierungen | Welt-FBX in Bytes | Nah | Mittel | Fern |
| --- | ---: | ---: | ---: | ---: | ---: |
| Soft Landing | 1.577 | 15.832.820 | 8.507.126 | 3.012.392 | 773.645 |
| Post Relief außen | 1.958 | 7.761.112 | 5.349.410 | 2.112.854 | 585.248 |
| Räumer | 100 | 3.588.304 | 200.168 | 75.272 | 28.652 |
| Hof als Ruine | 1.097 | 4.709.712 | 3.120.048 | 574.814 | 198.132 |
| Hof als Vorposten | 332 | 7.898.272 | 1.005.576 | 314.548 | 108.952 |
| Hof fertig | 657 | 13.040.780 | 1.995.044 | 643.070 | 217.806 |
| Porter bis Schacht | 789 | 7.953.072 | 1.748.492 | 596.624 | 213.084 |
| Höhle | 442 | 7.281.208 | 1.615.630 | 404.162 | 124.496 |
| H9 Fernziele | 4 | 237.872 | 7.244 | 7.244 | 7.244 |

[Messwerte je Ordner und Szene](messwerte-einbau.json) mit [check_install.py](../../art-source/world/check_install.py) gegen die tatsächlichen Dateien prüfen. Das Skript liest auch die Pflanzenmesswerte. Bei getrennter Pflanzenbibliothek den Ordner mit models.json und species.json als Argument übergeben. Die Abschätzung stammt aus [budget.py](../../art-source/world/budget.py).

Für den Importtest zuerst aus der Luke auf die Eingangsspitzen schauen, danach die Tore mit und ohne Kollision schalten, den Hofzustand tauschen, die Platte entfernen, durch die Schleuse laufen und den Aufzug benutzen. Besonders prüfen, ob der unsichtbare Sturz ab 5 m am Nordtor Schüsse blockiert, ob das Schild den Stamm am Hang trifft und ob bei der Rückfahrt Spieler und Kabine zusammenbleiben.

### Wasser und Bruchstellen der Halle

`M_Wasser` auf der einzelnen Fläche von `SM_Descent_Feuchte` braucht die lineare Maske `descent/Seep.png`. UV0 um je 0,5 verschieben und wiederholen. Rot steuert die Deckkraft. Grün tönt den Stein mit wetMultiplier und senkt die Rauheit von 0,84 auf 0,49. Blau senkt sie weiter auf 0,156 und glättet das Höhenbild bis auf 0,5. Für die Schale `M_Splitterschale` nur U um 0,5 verschieben. Der Alphakanal blendet zwischen Keramik und mit alphaTintMultiply abgedunkelter Keramik. Farb- und Höhenkarten verwenden weiter die jeweilige Größe in Metern. In Unreal die Transparenz und die Spiegelung in flachem Blickwinkel prüfen.

### Harz und Lichtschacht

Die vier Materiallisten mit Harz verwenden denselben Verlauf. Zwischen coreMultiply und edgeMultiply mit der Blickrichtung wie in edgeWeight mischen und mit der getönten Grundfarbe multiplizieren. Die Eigenleuchtfarbe übernimmt diese Mischung. Die zusätzliche Struktur bei Harz und Wurzeln liest die Betonfarbe in sRGB und verwendet die lineare Helligkeit. Faktor 1 plus multiplyByLuminanceGain mal die Differenz zur luminancePivot, Differenz auf ±0,08 begrenzen. Den neuen Einträgen mit kind spot in brut/hoehle.json den vollen Öffnungswinkel coneRadians in Bogenmaß geben. Die Blender-Probe nutzt leichte Streuung mit Dichte 0,0047 und Anisotropie 0,21. Helligkeit und Kosten der Lichtkegel im Spiel prüfen.
