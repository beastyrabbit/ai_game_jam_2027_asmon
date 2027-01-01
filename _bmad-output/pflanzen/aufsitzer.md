# Pilze und Pflanzen auf lebendem Holz

[Sechs Nahaufnahmen](bilder/Aufsitzer.webp) · [Rinde aus 50 cm](bilder/Borke.webp) · [Zehn Baumfamilien](bilder/Baumgarten.webp)

[Einzelteile in Blender](../../art-source/plants/Aufsitzer.blend) · [Ufer mit zwei Bäumen](../../art-source/plants/shore/Ufer.blend) · [Baumgarten mit 80 Formen](../../art-source/plants/Baumgarten.blend)

## Die sechs Formen

Oben auf der Tafel wachsen drei Pilze, unten drei Pflanzen. Die Bilder zeigen die Teile am Hohlstamm. Das Sonnenlicht stammt aus derselben Himmelseinstellung wie beim Ufer. Für die Nahaufnahmen wurde die Belichtung von −3,49 auf −3,11 erhöht.

| Form | Was man im Bild erkennt | Dreiecke von nah bis fern |
|---|---|---|
| [Sonnenkieme](bilder/Sonnenkieme.webp) | Ein offener Ring mit verdrehten Lamellen. An der Innenkante sitzen helle Sporen an feinen Fäden. | 21.456 / 3.854 / 996 / 226 |
| [Flutkelch](bilder/Flutkelch.webp) | Drei gewellte, innen hohle Trichter. Aus ihrem violetten Kern wachsen Sporenfäden bis an die türkisfarbene Wand. | 16.784 / 3.596 / 788 / 206 |
| [Sporenlicht](bilder/Sporenlicht.webp) | Sieben hängende Hüllen mit gedrehten Rippen, feinen Pusteln und einem leuchtenden Faden an der Spitze. | 18.016 / 4.268 / 1.352 / 170 |
| [Sichelfarn](bilder/Sichelfarn.webp) | Gebogene Wedel mit paarweise versetzten, gefalteten Blattspitzen. | 9.348 / 2.382 / 912 / 176 |
| [Trichterstern](bilder/Trichterstern.webp) | Dunkle Außenblätter, rote eingerollte Innenblätter und goldene Staubgefäße. | 6.066 / 1.132 / 300 / 112 |
| [Perlenbart](bilder/Perlenbart.webp) | Abhängende grüne Ranken mit tropfenförmigen Speichern und einzelnen warmen Lichtpunkten. | 16.502 / 4.108 / 1.208 / 260 |

Der [Baumgarten](bilder/Baumgarten.webp) zeigt von links nach rechts Schirmbaum, Hohlstamm, Wickelbaum, Zwillingskrone und Schleierbaum. Unten folgen Stelzknolle, Stufenstamm, Windtreppe, Netzbogen und Segelbaum. Jede der zehn Reihen in der Blender-Datei enthält die Varianten einer Familie. Die einzelnen Baumteile sind am gemeinsamen Ursprung des jeweiligen Baums gruppiert.

## Rinde und Ansatz

Die großen Furchen folgen der Wuchsrichtung des Holzes. Darüber liegt ein zweites Relief aus ungleich hohen Schuppen mit hellen Lippen, dunklen Spalten und kleinen Vertiefungen. Die kleine Struktur verändert die Oberflächennormalen und die Helligkeit. Sie verändert den äußeren Umriss des Stamms nicht. Die Wetterseite hat mehr Grün, der Fuß ist dunkler. Die zehn Familien unterscheiden sich in Farbe und Abstand der Rindenstrukturen. Die tragenden Formen der Katalogbäume bleiben erhalten. Die [neuen Kronen](baumkronen.md) verwenden dieselben Ansatzpunkte.

Die [Liste der Ansätze](../../art-source/export/plants/living/Aufsitzer.json) enthält 506 Stellen für die 80 modularen Bäume und weitere 24 für den separaten Hohlstamm und die drei nahen Schirmbäume. [hosts.py](../../art-source/plants/living/hosts.py) sucht einen freien Platz auf dem Holz und prüft das tatsächliche Überschneiden des Fußes mit der Rinde in den ersten drei Stufen. Zwölf Strahlen am Rand prüfen zusätzlich, ob hinter dem Fuß Holz liegt. Die Sonnenkieme benötigt 14 cm Radius, die übrigen Arten 12,2 cm, jeweils vor der Skalierung. Nach außen muss in Wuchsrichtung Platz sein. Überlappungen zwischen Blättern benachbarter Pflanzen bleiben möglich.

## Einbau in Unreal

1. Im [Pflanzenordner](../../art-source/export/plants/) die Bauanleitungen aus plants.json und variants.json.gz verwenden. [Baeume.json](../../art-source/export/plants/living/Baeume.json) gilt für die Familien 1 bis 10. Das alte Teil SM_P_Pilz dort auslassen. Den separaten Hohlstamm wie im [Waldtest](einbau.md) zusammensetzen. Seine früheren Pilzgruppen entfallen bei dieser Auswahl.
2. Unter dem Modellnamen des Baums die passenden Einträge aus Aufsitzer.json lesen. Jede FBX aus [living](../../art-source/export/plants/living/) hat ihren Nullpunkt im Fuß und wächst entlang +X. Z zeigt nach oben. Zuerst lokal mit scale skalieren, in Grad mit yaw, pitch und roll als FRotator drehen, dann um cm verschieben. Die Y-Spiegelung ist in der Liste enthalten. Zuletzt die gesamte Baumtransformation anwenden. Keine Kollision an diesen sechs Teilen.
3. M_Aufsitzer beidseitig und deckend anlegen. T_Aufsitzer als sRGB auf TexCoord 0 verwenden. Alpha enthält die lineare Höhe für feine Unebenheiten. Rauheit 0,69. Punktfarben linear importieren. Rot steuert Wind, Grün Durchlicht, Blau die hellen Sporen. Für die Blender-Probe wurde die Grundfarbe mit Blau und dem Faktor 2,1 für die Eigenleuchtfarbe multipliziert. Keine einzelnen Lichtquellen an den Sporen.
4. Bei den in Baeume.json unter wood genannten Teilen den Holzbereich von TexCoord 0 in Blender mit (UV − [0,0125 / 0,5125]) / 0,475 auf die ganze Bildfläche bringen. In Unreal entspricht das nach der V-Spiegelung einem Abzug von 0,0125 auf beiden Achsen. V mit frequency multiplizieren. T_Rinde_Farbe und T_Rinde_Relief aus detail verwenden und mit tintLinear je Familie färben. Beim separaten Hohlstamm und seinen Wurzeln bleiben die Koordinaten Grain auf TexCoord 1 erhalten.
5. T_Borke linear laden. Rot enthält Höhe, Grün die Helligkeit in den Furchen, Blau Rauheit. Am Hohlstamm beide Grain-Koordinaten mit 3,7 multiplizieren. Für die Blender-Probe blendet BarkBlend an den UV-Schnitten über 28 cm zu einer Projektion aus drei Richtungen über. In Unreal diese Maske aus den UV-Schnitten ableiten. Bei den übrigen Stämmen die feine Schicht aus drei Achsen projizieren, Wiederholung alle 62 cm geteilt durch frequency. Im Ufer beträgt die Stärke des feinen Reliefs 0,83 cm. In bewegten Instanzen die Projektion am Baum befestigen.
6. Die Aufsitzer separat nach Sichtweite schalten und vor der vereinfachten Fernform des Wirts ausblenden. Stufe 0 nur für den Blick direkt auf den Bewuchs verwenden. Für den 200-Bäume-Vergleich bleiben die Aufsitzer ausgeschaltet. Die Werte im [Waldtest](einbau.md) gelten weiterhin ohne Bewuchs.

Die sechs [FBX](aufsitzer.json) belegen zusammen 3.389.464 Byte vor dem Import. Das gemeinsame Farbbild belegt 2.976.911 Byte und die zusätzliche Rindenschicht 1.579.043 Byte. Alle sechs Nahformen zusammen ergeben 88.172 Dreiecke. Der Baumgarten zeigt bewusst alle Stellen gleichzeitig. In Unreal sind Ausblendung, Wind, Größe im Paket und Bildzeit noch zu prüfen.

## Erzeugung

Im [Quellordner](../../art-source/plants/living/) erzeugen maps.py und bark.py die beiden Bilder mit NumPy und Pillow. Anschließend in Blender 5.3.1 plants.py mit den Argumenten `living`, `hosts` und `grove` jeweils einzeln starten. Die vorhandenen Nahmodelle und der Katalog müssen dabei verfügbar sein. check.py mit `living` prüft die sechs FBX. Für die Uferbilder build.py aus dem Ordner shore mit dem vorbereiteten Arbeitsordner, `Geflecht test residents write` und danach verify.py in der gespeicherten Szene ausführen. inspect_grove.py erhält einen zweiten Arbeitsordner für die zehn Katalogansichten. panels.py setzt daraus mit den zwei Arbeitsordnern in dieser Reihenfolge die Tafeln zusammen.
