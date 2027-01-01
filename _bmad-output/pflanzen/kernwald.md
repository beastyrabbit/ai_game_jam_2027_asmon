# Kernwald auf dem Gelände von jam/welt

Die [Fleckenliste](../../art-source/export/plants/hain/Kernflecken.json.gz) ergänzt die 572 Standorte aus [kern-hain.json](../../art-source/export/plants/kern-hain.json). Die 44.473 Gruppen belegen zusammen 367.768 Byte. Die Höhen kommen beim Aufstellen aus dem Gelände **fb0274bf**. Die Hauptkarte und die Geländedateien bleiben unverändert.

![Weg durch den Kernwald](bilder/Kernwald-Wald.webp)

![Sumpfwald vom Dach](bilder/Kernwald-Dach.webp)

Die beiden Blender-Ansichten verwenden unverändert die Kameras wald und dach_sued aus dem [Hain](hain.md). Der Blick zwischen den Bäumen beginnt auf etwa 1,61 m über dem neuen Boden. Die gelbe Sonne steht bei 156° und 4° Höhe, die pinke bei 163° und 7°. Die Bergkulisse, der Dunst und die Brüstung dienen der Ansicht. Die Gebäude fehlen. Die [40-m-Probe](sumpf.md) zeigt zusätzliche Wegdetails und die handgesetzten Wurzelbögen. Diese lokalen Einzelstücke gehören nicht zur Fleckenliste.

## Wie viel gleichzeitig in Reichweite liegt

| Stufe | Einzelpflanzen auf der Karte | Höchstens im Nahbereich | Mit Ferngruppen und 572 Standorten | Sichere Obergrenze auch zwischen Zentimetern |
|---|---:|---:|---:|---:|
| Niedrig | 153.644 | 1.164 | 6.722 | 6.805 |
| Mittel | 301.305 | 4.624 | 17.059 | 17.243 |
| Hoch | 440.222 | 10.488 | 34.708 | 35.101 |

Die beiden mittleren Spitzenwerte gelten für das Zentimeterraster über 440 × 840 m. Sie können an verschiedenen Stellen auftreten. Eine Ferngruppe ersetzt ihre Einzelpflanzen vollständig. Die Rechnung zählt rundum, auch hinter der Kamera und hinter Hindernissen. Sie zählt jeden Baum mit seinen Aufsitzern einmal. Wie viele Objekte nach Sichtkegel und Verdeckung wirklich auf dem Bildschirm erscheinen und wie schnell Unreal sie zeichnet, bleibt ein Spieltest.

Der [Erzeuger](../../art-source/plants/hain/field.py) zerlegt die Karte in immer kleinere Rechtecke. Liegt ein ganzer Bereich in einem Sichtkreis, zählt dessen Gewicht überall im Bereich. Schneidet der Kreis die Kante, geht sein Gewicht nur in die Obergrenze ein. Ein Bereich entfällt, wenn er das gefundene Maximum nicht mehr übertreffen kann. Für beliebige Zwischenpositionen umschließen zusätzlich um 0,708 m erweiterte Kreise alle Kamerapunkte einer Meterzelle. Die [Messwerte](../../art-source/export/plants/hain/Kernprobe.json) enthalten die Spitzenpositionen in Metern nach Osten und Norden. Die [Gegenprobe](../../art-source/plants/hain/check_field.py) zählt dort alle Kreise direkt aus dem komprimierten Export.

## Einbau und Schutzbereiche

Der [Einbau für Unreal](einbau-kernwald.md) erzeugt die Dateien für den Lader. Für den Dachblick wurden 39.469 geeignete trockene Standorte neu gruppiert. Größere Schuppenbüsche bilden runde Inseln zwischen flacheren Farnen und offenen Streifen. Im Umkreis von 62 m um die Waldkamera bleibt die Verteilung erhalten. Die drei Laubfarben sind auf 59 % der linearen Helligkeit gesetzt. Die [21 Nebelbänder](../../art-source/export/plants/hain/Nebel.json) liegen über Wasser und in Senken.

- Die Liste enthält 86 Vorlagen. Jede Zeile in rows benennt Ost- und Südposition in Zentimetern, Vorlagenindex und Drehung in Grad. Die lokalen Ost- und Südwerte der Mitglieder um die Drehung der Gruppe drehen, addieren und dann in Metern mit umgekehrtem Südwert an terrain.height übergeben. Die Mitgliedsdrehung addieren und die Größe durch 1.000 teilen. Schwimmteller verwenden levelCm plus 0,9 cm. Die übrigen Teile im Prüfbild 1,6 cm einsenken.
- Stufe 0, 1 oder 2 einschalten und Mitglieder mit größerem minTier überspringen. Den horizontalen Abstand zur Gruppenmitte mit rangeM[rangeIndex][Stufe] vergleichen. Darüber bis farM denselben Fleck durch eine [vereinfachte Silhouette](../../art-source/plants/hain/far_cover.py) ersetzen. Bei farM gleich null entfällt die Fernform. Nach Vorlage und Material instanzieren. Alle Flecken bleiben ohne Kollision.
- Die Prüfung umfasst die 480 Sperrflächen, 1.541 Landungsobjekte, fünf Wege, zehn Sichtlinien und den Höhenbereich vor der Dachkamera. Die Schutzzonen am Nordtor, vor dem Ostgeschütz und an der Südbresche sind konservativ gewählte Rechtecke. Um den toten Baum bleiben 58 m Radius frei. Die Prüfungen berücksichtigen die Ausdehnung der Gruppen und die maximale Geländehöhe unter den Mitgliedern. Die vorhandenen Standorte werden mit ihren neu abgefragten Fußhöhen separat geprüft. Keine Überschneidungen. Der kleinste zusätzliche Abstand der Gruppen außerhalb der Wegreserven beträgt 13,3 cm.
- Die Hochstufe nutzt im Fernbereich bis zu 460 m für das rote Segel. Bei zu hoher Last zuerst den tatsächlichen Sichtkegel und die Verdeckung im Spiel messen. Die 40 MB für das gepackte Spiel bleiben bis zum Cook offen.

## Erneut prüfen

Als Ausgabeordner einen Ordner mit art-source/world/terrain.py und art-source/export/world/terrain aus jam/welt fb0274bf nutzen. Die sechs H_Terrain-PNGs über LFS laden. Für die Bilder wird zusätzlich water.json benötigt. In art-source/plants zuerst core.py in Blender mit zones und dem Ausgabeordner laufen lassen. Dann hain/scene.py mit marsh audit check und dem Ordner für die Größen aller drei Detailstufen ausführen. Anschließend hain/field.py mit dem Ordner in Python starten und mit hain/check_field.py gegenprüfen. Für die Aufnahmen hain/scene.py in Blender mit field beziehungsweise field roof und zuletzt dem Ordner starten. Die [Bildausgabe](../../art-source/plants/hain/marsh_panel.py) übernimmt wald.png und dach.png zusammen mit den Bildern der Sumpfprobe.
