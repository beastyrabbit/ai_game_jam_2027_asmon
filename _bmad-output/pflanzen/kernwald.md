# Kernwald auf dem Gelände von jam/welt

Die [Fleckenliste](../../art-source/export/plants/hain/Kernflecken.json.gz) ergänzt die 572 Standorte aus [kern-hain.json](../../art-source/export/plants/kern-hain.json). Die 66.134 Gruppen belegen zusammen 557.496 Byte. Die Höhen kommen beim Aufstellen aus dem Gelände **0f32cc65**. Die Hauptkarte und die Geländedateien bleiben unverändert.

![Lehmstraße, Pflaster, Bohlen und Wurzelpfad](bilder/Wege.webp)

Die [Lehmstraße](bilder/Weg-Lehm.webp) trägt zwei ausgefahrene Spuren mit aufgeworfenen Rändern, Profilabdrücken und Pfützen. Das Profil ist in die Oberfläche eingedrückt. Waagerechte Wasserflächen schneiden die modellierten Mulden. Vier [Grasmodelle](../../art-source/plants/hain/verge.py) folgen der Böschung in drei Detailstufen. Im [Pflaster](bilder/Weg-Platten.webp) fehlen einzelne Platten, andere sind abgesackt oder haben gebrochene Ecken. In den Fugen sitzen kleine Bruchstücke, Moos und gefaltete Blätter. Die [Steinoberfläche](../../art-source/plants/hain/slate.py) ist auf den Seitenflächen separat projiziert. Die [Bohlen](bilder/Weg-Bohlen.webp) liegen quer zum Hang und haben eingelassene Stifte. Über den [Wurzelpfad](bilder/Weg-Wurzeln.webp) laufen gebogene Wurzeln. Der [Wegbau](../../art-source/plants/hain/trails.py) erzeugt 26 Dschungelabschnitte mit insgesamt rund 734 m Länge und eine [separate Zufahrt mit Oststraße](zufahrt.md). Boden, Steine, Abflussrinnen, Pfosten, Zaunreste, Reifenfragmente und niedriger Bewuchs teilen die lokalen Koordinaten jedes Abschnitts. Die ursprüngliche Nordrampe trägt die neue Deckschicht. Die vier Fundamente bleiben unverändert. Die Geländekollision bleibt die Lauffläche. Es gibt keine Wasserquerungen. Die optischen Höhenunterschiede unter den Füßen sind im Spiel zu prüfen.

![Früher links und heute rechts](bilder/Dachvergleich.webp)

![Weg durch den Kernwald](bilder/Kernwald-Wald.webp)

![Sumpfwald vom Dach](bilder/Kernwald-Dach.webp)

Die beiden Blender-Ansichten verwenden unverändert die Kameras wald und dach_sued aus dem [Hain](hain.md). Der Blick zwischen den Bäumen beginnt auf etwa 1,66 m über dem neuen Boden. Die gelbe Sonne steht bei 156° und 4° Höhe, die pinke bei 163° und 7°. Die Bergkulisse, der Dunst und die Brüstung dienen der Ansicht. Die Gebäude fehlen. Die [40-m-Probe](sumpf.md) zeigt zusätzliche Wegdetails und die handgesetzten Wurzelbögen. Diese lokalen Einzelstücke gehören nicht zur Fleckenliste.

## Gras und Boden im Vergleich

Die linke Hälfte zeigt jeweils 183cb813, die rechte die gleiche Kamera nach der Umverteilung. Am Weg stehen jetzt 9.664 Büschel mit wechselnder Breite und Dichte. Weitere 13.710 verteilen sich in kleinen Gruppen um die vorhandenen Unterholzstandorte. Auf der Lehmstraße liegen flache Erhebungen und kurze Halme zwischen den Fahrspuren. Sie gehören zum jeweiligen Wegmodell.

[Lehmweg](bilder/Bodenvergleich-Lehm.webp) · [Plattenweg](bilder/Bodenvergleich-Platten.webp) · [Waldbogen](bilder/Bodenvergleich-Wald.webp) · [Dach](bilder/Bodenvergleich-Dach.webp)

Die [Bodenmischung](../../art-source/plants/hain/silt.py) nutzt die Moos-, Laub- und Wegmasken des Geländes. Ein Grundmuster von 8,4 m und kleinere Unterbrechungen von 1,72 m wechseln zwischen Moos, Laub, Erde und freiliegendem Stein. Das ist die Blender-Referenz für das Weltmaterial. Der Pflanzenimport setzt das Gelände selbst nicht auf.

## Wie viel gleichzeitig in Reichweite liegt

| Stufe | Einzelpflanzen auf der Karte | Höchstens im Nahbereich | Mit Ferngruppen und 572 Standorten | Sichere Obergrenze auch zwischen Zentimetern |
|---|---:|---:|---:|---:|
| Niedrig | 207.727 | 2.031 | 12.785 | 12.922 |
| Mittel | 387.899 | 6.969 | 32.258 | 32.580 |
| Hoch | 560.364 | 18.706 | 48.791 | 49.215 |

Die beiden mittleren Spitzenwerte gelten für das Zentimeterraster über 440 × 840 m. Sie können an verschiedenen Stellen auftreten. Eine Ferngruppe ersetzt ihre Einzelpflanzen vollständig. Die Rechnung zählt rundum, auch hinter der Kamera und hinter Hindernissen. Sie zählt jeden Baum mit seinen Aufsitzern einmal. Wie viele Objekte nach Sichtkegel und Verdeckung wirklich auf dem Bildschirm erscheinen und wie schnell Unreal sie zeichnet, bleibt ein Spieltest.

Der [Erzeuger](../../art-source/plants/hain/field.py) zerlegt die Karte in immer kleinere Rechtecke. Liegt ein ganzer Bereich in einem Sichtkreis, zählt dessen Gewicht überall im Bereich. Schneidet der Kreis die Kante, geht sein Gewicht nur in die Obergrenze ein. Ein Bereich entfällt, wenn er das gefundene Maximum nicht mehr übertreffen kann. Für beliebige Zwischenpositionen umschließen zusätzlich um 0,708 m erweiterte Kreise alle Kamerapunkte einer Meterzelle. Die [Messwerte](../../art-source/export/plants/hain/Kernprobe.json) enthalten die Spitzenpositionen in Metern nach Osten und Norden. Die [Gegenprobe](../../art-source/plants/hain/check_field.py) zählt dort alle Kreise direkt aus dem komprimierten Export.

## Einbau und Schutzbereiche

Der [Einbau für Unreal](einbau-kernwald.md) erzeugt die Dateien für den Lader. Die Verteilung nutzt unregelmäßige Gruppen um gemeinsam gestreute Samen. Feuchte Mulden, trockene Kuppen, Kronenschatten, Lichtungen und Wegsäume erhalten je eine eigene Mischung. Die [acht neuen Formen](../../art-source/plants/hain/colonies.py) sind Kupferkelch, Nebelspindel, Glasbeere, Faltpalme, Aschenstern, Flutband, Polsterkoralle und Dornschopf. Die Fernformen nehmen die lokalen Positionen, Wuchsformen und Farben der dominanten Pflanzen auf. Für 18 m um den Wurzelbogen stammt die [Verteilung](../../art-source/plants/hain/wegkurve.json) aus a66cb724. Zwei Bäume wurden wegen der höheren Kuppen auf 80 und 90 Prozent ihrer Größe gesetzt, damit alle Sichtlinien frei bleiben. Danach verändert [Gruppen.json](../../art-source/export/plants/hain/Gruppen.json) die Größe von 329 Bäumen mit Faktoren von 0,48 bis 1,79. 181 davon wechseln zusätzlich ihren Standort. Die Größen und Positionen des Wurzelbogens bleiben geschützt. In den beiden fernen Detailstufen sitzen [Moosfäden](../../art-source/plants/hain/tassels.py) an den äußeren Kronen. Die drei Laubfarben sind auf 59 % der linearen Helligkeit gesetzt. Die [21 Nebelbänder](../../art-source/export/plants/hain/Nebel.json) liegen über Wasser und in Senken.

- Die Liste enthält 102 Vorlagen. Jede Zeile in rows benennt Ost- und Südposition in Zentimetern, Vorlagenindex und Drehung in Grad. Die lokalen Ost- und Südwerte der Mitglieder um die Drehung der Gruppe drehen, addieren und dann in Metern mit umgekehrtem Südwert an terrain.height übergeben. Die Mitgliedsdrehung addieren und die Größe durch 1.000 teilen. Schwimmteller verwenden levelCm plus 0,9 cm. Die übrigen Teile im Prüfbild 1,6 cm einsenken.
- Stufe 0, 1 oder 2 einschalten und Mitglieder mit größerem minTier überspringen. Den horizontalen Abstand zur Gruppenmitte mit rangeM[rangeIndex][Stufe] vergleichen. Darüber bis farM denselben Fleck durch eine [vereinfachte Silhouette](../../art-source/plants/hain/far_cover.py) ersetzen. Bei farM gleich null entfällt die Fernform. Nach Vorlage und Material instanzieren. Alle Flecken bleiben ohne Kollision.
- Die Prüfung umfasst die 480 Sperrflächen, 1.541 Landungsobjekte, fünf Wege, zehn Sichtlinien und den Höhenbereich vor der Dachkamera. Die Schutzzonen am Nordtor, vor dem Ostgeschütz und an der Südbresche sind konservativ gewählte Rechtecke. Um den toten Baum bleiben 58 m Radius frei. Die Prüfungen berücksichtigen die Ausdehnung der Gruppen und die maximale Geländehöhe unter den Mitgliedern. Die vorhandenen Standorte werden mit ihren neu abgefragten Fußhöhen separat geprüft. Keine Überschneidungen. Der kleinste zusätzliche Abstand der Gruppen außerhalb der Wegreserven beträgt 12 cm.
- Auf der hohen Stufe enden die kleinen und mittleren Fernformen bei 175 und 290 m. Die Nahbereiche bleiben erhalten. Die Hochstufe nutzt im Fernbereich bis zu 460 m für das rote Segel. Bei zu hoher Last zuerst den tatsächlichen Sichtkegel und die Verdeckung im Spiel messen. Die [20 größten Rohdateien und mögliche Einsparungen](groessen.md) sind separat aufgeführt. Die vorläufigen 60 MB für Pflanzen und Wege bleiben bis zum Cook offen.

## Wenn die Bildrate einbricht

Die 572 Standorte enthalten zusammen höchstens 19.376 Einzelteile bei vollständigen Kronen, Moosfäden und allen ausgewählten Aufsitzern. Von 23.374 Grasbüscheln am Weg und auf den Hügeln fallen höchstens 1.532, 2.554 und 3.450 in die drei Sichtweiten. Die [Gegenprobe für den Wegsaum](../../art-source/plants/hain/check_verge.py) erhält den Ausgabeordner des Installers. Dafür wurden die Radien um 0,708 m erweitert und die Treffer auf dem Meterraster ausgezählt. Mit allen 2.327 zusätzlichen Pfad- und Hangpflanzen, 26 Wegabschnitten, 84 zusätzlichen Instanzen beider Straßenzustände und einem Wahrzeichen ergeben sich konservativ 35.696, 56.376 und 73.907 einzelne Platzierungen rundum. Diese Obergrenzen rechnen auch hinter der Kamera und zählen alle Baumteile gleichzeitig. Die Zahl der tatsächlich sichtbaren Instanzen und Zeichenaufrufe kann nur Unreal liefern.

1. Zunächst Schatten der Fernformen SM_Insel abschalten. Die Bodendeckung bleibt vollständig.
2. Jenseits der halben Fernweite auf die einfachste Gruppenstufe schalten. Bei schwacher Hardware von Anfang an LOD2 für Ferngruppen verwenden.
3. Die äußere Reichweite niedriger Farne und Bodendecker zuerst reduzieren. Für rangeIndex 1 von 175 auf 155 bzw. 90 m gehen, dann für rangeIndex 2 von 290 auf 230 bzw. 140 m. Die großen Segel bleiben als Orientierung stehen.
4. Erst danach die Grenzen zwischen Einzelpflanzen und Gruppen von hoch auf mittel bzw. niedrig verschieben. Übergabe je Fleck im selben Bild, ohne Lücke. In der Nähe bleiben die Mitglieder der Stufe 0 einschließlich Moos und Uferpflanzen erhalten. Die Weggeometrie unter den Füßen bleibt unverändert.

## Erneut prüfen

Als Ausgabeordner einen Ordner mit art-source/world/terrain.py und art-source/export/world/terrain aus jam/welt 0f32cc65 nutzen. Die sieben H_Terrain-PNGs über LFS laden. Für die Bilder wird zusätzlich water.json benötigt. In art-source/plants zuerst core.py in Blender mit zones und dem Ausgabeordner laufen lassen. Dann hain/scene.py mit marsh audit check und dem Ordner für die Größen aller drei Detailstufen ausführen. Anschließend hain/field.py mit dem Ordner in Python starten und mit hain/check_field.py gegenprüfen. Für die Aufnahmen hain/scene.py in Blender mit field beziehungsweise field roof und zuletzt dem Ordner starten. Die [Bildausgabe](../../art-source/plants/hain/marsh_panel.py) übernimmt wald.png und dach.png zusammen mit den Bildern der Sumpfprobe.

Die vier Nahaufnahmen entstehen mit den Argumenten `field trail Lehm`, `field trail Platten`, `field trail Bohlen` und `field trail Wurzeln` vor dem Ausgabeordner. Die Nahaufnahmen begrenzen das Unterholz auf 115 m. [trail_panel.py](../../art-source/plants/hain/trail_panel.py) erhält den Ausgabeordner und die frühere Dachansicht aus a66cb724. Für die vier Bodenvergleiche zusätzlich den Ordner mit den ursprünglichen PNG-Aufnahmen aus 183cb813 als drittes Argument übergeben.
