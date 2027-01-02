# 3D-Modelle: Stand und Übergabe

Stand 2. Januar 2027. Ob ein Modell gut aussieht, entscheidet der User. Für Spare sind der Grundkörper und drei vollständige Rüstungen und drei weitere Einzelteile zum Mischen bereit.

## Tender Ovid · statischer Test für Unreal

[Vergleich, Einbau und Hochrechnung](ovid-standtest.md) · [FBX](../../art-source/export/ovid-still/SM_Ovid_Study.fbx) · [Prüfung](../../art-source/export/ovid-still/Checks.json)

Die gesamte Standprobe ist auf 198.514 Dreiecke reduziert. Der Test bleibt von der alten Spielfigur getrennt. Aus zwei Metern bleibt der Umriss in beiden Auflösungen erhalten. Bei 50 cm werden besonders Stiche und Webmuster weicher. 2048 belegt mit FBX 21.983.704 Byte, 4096 belegt 42.367.957 Byte. Beide Fassungen sind nach Rückimport in Blender geprüft. Der Test in Unreal 5.9 und das Urteil des Nutzers stehen aus.

## Tender Ovid · Nahprobe zur Entscheidung

Die alte Spielfigur ist abgelehnt. Die [neue Standprobe](../../art-source/soldiers/ovid/Ovid_Study.blend) wartet auf das Urteil des Nutzers. Sie zeigt die rechte Hand mit der Kette und den Schnitt des Gewands. Die linke Hand und Teile der linken Schulter stammen noch aus dem alten Modell. Der Kopf ist ein Platzhalter. Für die Spielfigur fehlen die Übertragung der Details, die Prüfung in Bewegung und der Test in Unreal 5.9.

[Werkstatt mit hartem Seitenlicht](bilder/spare-ovid-study-quality-workshop.webp) · [Robe bis zum Saum](bilder/spare-ovid-study-quality-fall.webp) · [Falten ohne Material](bilder/spare-ovid-study-quality-grey-fall.webp)

| Abstand | Bisher | Neu | Ohne Material | Gitter |
| --- | --- | --- | --- | --- |
| 2 m | [Oberkörper](bilder/spare-ovid-study-old-body.webp) | [Oberkörper](bilder/spare-ovid-study-quality-body.webp) | [Form](bilder/spare-ovid-study-quality-grey-body.webp) | [Netz](bilder/spare-ovid-study-quality-wire-body.webp) |
| 50 cm | [Schulter](bilder/spare-ovid-study-old-detail.webp) | [Schulter](bilder/spare-ovid-study-quality-detail.webp) | [Form](bilder/spare-ovid-study-quality-grey-detail.webp) | [Netz](bilder/spare-ovid-study-quality-wire-detail.webp) |
| 50 cm | [Hand](bilder/spare-ovid-study-old-near.webp) | [Hand](bilder/spare-ovid-study-quality-near.webp) | [Form](bilder/spare-ovid-study-quality-grey-near.webp) | [Netz](bilder/spare-ovid-study-quality-wire-near.webp) |
| 50 cm | [Brust](bilder/spare-ovid-study-old-chest.webp) | [Brust](bilder/spare-ovid-study-quality-chest.webp) | [Form](bilder/spare-ovid-study-quality-grey-chest.webp) | — |

Die vier Vergleiche zeigen dieselbe Kameraposition, Beleuchtung und Grundhaltung aus Idle, Bild 10. Die Abstände gelten für den jeweiligen Zielpunkt. In der zweiten Probe sind beide Schulterlagen, Oberteil und Rock über Körperformen simuliert und danach angepasst. Der Gürtel rafft das Oberteil, die langen Falten laufen in den eingefassten Saum. Eine genähte Lederlasche mit Schließe hält die obere Lage an der Schulter. Goldgarn, gewachste Borte und verkratztes Metall reagieren unterschiedlich auf das Licht. Staub sitzt am Saum, Öl und Abrieb an Manschetten, Gürtel und rechter Brust. Bei der Kettenhand gehen Nagelbett und Nagelrand direkt in die Haut über. Die Finger haben verschiedene Breiten, die Handinnenfläche ist heller und die Falten tragen Ölspuren.

Das Arbeitsmodell im Studio hat 4.988.808 sichtbare Dreiecke und belegt 41.454.629 Byte. Licht, Leder und Webmuster sind eingepackt. Nach dem Speichern erneut geöffnet und in Cycles gerendert. Die Werkstatt ist eine separate Lichtprobe aus `workshop.py`. Sie gehört weder zur gespeicherten Standpose noch zum Spiel.

**Probe für den Export.** Die [sieben Stoffflächen](../../art-source/soldiers/ovid/Textile/Ovid_Textile.fbx) haben zusammen 111.608 Dreiecke. Oberteil, Rock, beide Lagen der rechten Schulter, Ärmel, Manschette und Stola teilen sich vier Karten in 4096 und 2048. Die [Zuordnung](../../art-source/soldiers/ovid/Textile/Textile.json) enthält Farbraum, Richtung der Normalen, Kanalbelegung und Materialwerte. Normalen, Krümmung und Verschattung stammen aus den geformten Stoffflächen. Die Dicke folgt dem Schnitt mit feinem Gewebeprofil. Alle sieben Flächen haben einen Metallanteil von null. Stickerei, Schmuck, Hand und Zubehör sind im Blender-Modell ausgearbeitet und noch nicht in diese Übertragung einbezogen. Die Bilder zeigen die Blender-Probe.

**Prüfung.** Nach dem FBX-Rückimport alle 334.824 Dreiecksecken in Position und UV verglichen. Keine flachen Flächen, keine Überschneidungen innerhalb oder zwischen den sieben UV-Bereichen. Höchstes gemessenes Streckverhältnis 1,424. In jedem Teil liegen 95 Prozent der Flächen bei höchstens 1,11. Alle acht Karten erneut geladen. Beide Auflösungen und FBX mit JSON zusammen 78.279.586 Byte. Für das Spiel später nur eine Auflösung verwenden.

In der alten vollständigen Figur fallen 728, 46 und 15 Dreiecke in den drei UV-Stufen auf eine Linie oder einen Punkt zusammen. Dreidimensional haben alle eine Fläche. Die FBX enthalten bewusst keine privaten Bildpfade. Beim nächsten Export der Figur die UV-Prüfung und Zuordnung auf alle Teile ausdehnen und bei der Übergabe Patience auf zwei geöffneten Händen ablegen.

Für einen Neubau ein frisches Zielverzeichnis nutzen. Innerhalb eines Durchgangs verwenden die Bild- und Exportläufe dieselben vier gespeicherten Stoffsimulationen. Das Licht kommt aus der eingepackten Nahprobe.

```sh
bash art-source/soldiers/ovid/study.sh /tmp/ovid-study
```


## Tender Ovid · bisherige Spielfigur für H7 und Dach

[Entwurf und Modell](bilder/spare-ovid-02.webp) · [Bewegungen](bilder/spare-ovid-moves.mp4) · [Gesprächsabstand](bilder/spare-ovid-close.webp) · [Stand](bilder/spare-ovid-Idle10.webp) · [Schritt](bilder/spare-ovid-Walk22.webp) · [Segen](bilder/spare-ovid-Bless38.webp) · [Siegel](bilder/spare-ovid-Seal26.webp) · [Aufdrücken](bilder/spare-ovid-Seal49.webp) · [Übergabe](bilder/spare-ovid-Offer52.webp)

[Blender](../../art-source/soldiers/ovid/Ovid.blend) · [Modell](../../art-source/export/ovid/SK_Ovid.fbx) · [Zeitmarken, Größen und Anschlüsse](../../art-source/export/ovid/Ovid.json) · [Prüfung](../../art-source/export/ovid/checks.json)

Der breite, flach auslaufende Fächer sitzt auf einem engen Stirnreif. Das Elfenbein der Robe ist an den Säumen verschmutzt und mit goldenen Stichen repariert. Auf der dunklen Stola sitzt die Zahnradsonne. Die eigenen Webmuster, Ärmel, Hut, Brustzeichen und der Gürtel stammen aus der [Kostümprobe](../../art-source/characters/ovid/Ovid_Probe.blend) aus `60f57fb`. Die Probe wurde in Blender 5.3.1 gespeichert. Blender 5.2.1 warnt beim Öffnen vor möglichen Unterschieden. Das neue Modell wurde in 5.2.1 gebaut, gespeichert und wieder geöffnet.

**Lieferung.** Drei Stufen mit 50.894, 14.997 und 5.775 Dreiecken. Acht FBX mit insgesamt 5.087.280 Byte. Mit beiden PNG vor dem Packen 5.764.571 Byte, mit beiden JSON-Dateien 5.767.746 Byte. Ovid nutzt die 70 Grundknochen von Spare und 16 zusätzliche für die Hutbänder, den Überwurf, den Fächer, Robe, Stola, Kette, Kännchen und Übergabe. `Ovid_Head` ist ein abnehmbarer Platzhalter ohne fertiges Gesicht. Der Hals endet beidseits mit 20 Punkten auf `neck_02` wie bei Face01. Hut und Stirnreif bleiben am Körper. Beim endgültigen Kopf die Höhe und Breite am Stirnreif noch einmal prüfen.

**Bewegungen bei 30 Bildern pro Sekunde.** Die Figur steht in `Idle` und geht in `Walk` auf der Stelle. Beide laufen in Schleife. Den Körper beim Gehen mit 39 cm/s nach vorne bewegen. `Bless` hebt das Ölkännchen und schwenkt es an der Kette. `smoke` bezeichnet die Öffnung am Ausguss für einen späteren Raucheffekt. `Seal` zeigt das Messingsiegel wie in der Zeichnung rechts im Bild, also an Ovids linker Hand. Bei Bild 47 aufdrücken, bei Bild 53 das Teil `Ovid_Seal` an der Hand ausblenden und das Zeichen am Ziel übernehmen. `seal_center` bezeichnet den Kontaktpunkt. Die Aufnahmen zeigen nur Ovids Seite der Bewegung.

**Übergabe.** Bei `Offer` Kännchen samt Kette und Siegel ausblenden. Die bestehende Patience mit `StoryMarks = 7` an `offer` führen. Der Waffenursprung liegt in Ruhe auf dem Figurenursprung mit gleichen Achsen. Alle Bezugspunkte in der JSON stehen in Unreal-Modellachsen. Über die inverse Ruhepose des zugehörigen Knochens in lokale Punkte umrechnen. Die Übergabe beginnt bei Bild 53. Ab Bild 61 die Waffe bei Spare führen. Figur und Waffe verwenden getrennte Spieldateien.

**Material und Prüfung.** Beide Bilder als lineare Daten lesen. Die drei Kanäle von `Jacquard.png` tragen Blattmotiv, Webstruktur und Abrieb. `Galloon.png` enthält die Goldborte. Stoffflächen beidseitig zeichnen. Das Farbattribut `Workshop` begrenzt Öl und Ruß. Die Materialschaltungen liegen in der Blender-Datei. Geprüft wurden alle 387 Bewegungsbilder nach erneutem Einlesen, alle drei Halsanschlüsse und die Bodenhöhe in 2.307 Stichproben einschließlich Zwischenbildern. In der Nahstufe keine Schnitte des Gefäßkörpers mit der Figur in 296 Bildern und von Patience mit der Figur in 62 Bildern bis zur Abgabe. Keine vollständige Prüfung aller Stofflagen gegeneinander. In Unreal 5.9 bleiben die Materialien, der endgültige Kopf, Rauch, Gegenstände und der Wechsel zur Spielerhand zu testen.

```sh
bash art-source/soldiers/ovid/release.sh /tmp/dch-ovid
```

## Door Opener (Entwurf Schleuse) · H2, Waffenschrank Post 142

[Vorn](bilder/waffen-schleuse-hero.webp) · [Seite](bilder/waffen-schleuse-side.webp) · [Nahansicht](bilder/waffen-schleuse-detail.webp) · [In Spares Händen](bilder/waffen-schleuse-held.webp) · [Durchladen](bilder/waffen-schleuse-pump.webp) · [Schulterblick](bilder/waffen-schleuse-player.webp) · [Ich-Perspektive](bilder/waffen-schleuse-hands.webp) · [Nachladen](bilder/waffen-schleuse-change.webp)

[Blender](../../art-source/weapons/schleuse.blend) · [Spieldatei](../../art-source/export/schleuse/SK_Schleuse.fbx) · [Maße und Zeitmarken](../../art-source/export/schleuse/Schleuse.json) · [Messwerte](../../art-source/export/schleuse/checks.json)

Entwurf 04 mit Doppellauf, beschlagenem Kolben und roten Reservepatronen in den Schlaufen. Visier, Schlaufen, Kassette, Kolben und Mündungsaufsätze lassen sich über die in `removable_bones` genannten Knochen einzeln ausblenden und ersetzen. Außenmaße 84,68 × 10,55 × 22,26 cm. Die drei Stufen haben 24.860, 12.178 und 4.459 Dreiecke. Vor dem Packen 2.402.892 Byte für fünf FBX, mit den beiden JSON-Dateien 2.411.005 Byte. Die [gemeinsame Maske](../../art-source/export/field/T_Service_Wear.png) mit 468.109 Byte und 18 vorhandene [Stock01-Kacheln](../../art-source/export/spare/helmet01-stock/) mit 326.584 Byte werden wiederverwendet.

**Spielwerte.** `schrotflinte` heißt im Spiel „Door Opener“. Die Spielwerte stammen aus `9aa661f`. Sechs Schuss, 95 pro Minute. Schussbewegung 0,60 s, Auswurf bei 0,30 s. Nachladen dauert 2,40 s. Die Kassette löst sich bei 0,36 s und sitzt bei 65 % wieder fest, also nach 1,56 s. Die Spielzeit gilt auch zwischen Einzelbildern. Bei Boni die Zeitmarken proportional verschieben. `Fill` ist die Zahl geladener Patronen geteilt durch sechs, verglichen mit UV0.x. Die roten Patronen am Kolben zeigen die Reserve als Schmuck. Sie bleiben beim Nachladen am Kolben.

**Einbau.** Die Anschlüsse in `ue_reference_sockets` stehen in Unreal-Modellachsen. Über die inverse Ruhepose des jeweiligen Knochens in lokale Punkte umrechnen. `Grip_R` auf `Weapon_R`, `Stock` an `Shoulder_R` aus [Spare](../../art-source/export/spare/modules/sizes.json). Die linke Hand mit `Palm_L` am bewegten `Foregrip_L` führen. Der Vordergriff auf `bolt` fährt bis zu 3,35 cm zurück. `MagTarget` bleibt am Gehäuse, `Magazine` folgt der Kassette. `Muzzle` liegt mittig zwischen den beiden Öffnungen, `Muzzle_L` und `Muzzle_R` sitzen an den Läufen für die Effekte. `Eject` sitzt rechts. `slots` liefert die Punkte für Visier, Magazin, Anhänger und Siegel. `ShellLoop` gehört zur abnehmbaren Schlaufe. Die Aufhebebox aus `pickup_collision` mit Mittelpunkt und Halbausdehnungen in cm nur für die Überlappungsabfrage bei liegender Beute verwenden.

**Prüfung.** In Blender alle fünf FBX zurückgelesen. 19 Bilder Schuss und 73 Bilder Nachladen nachgemessen. Mit Spare Set 01 in allen drei Stufen an 25 Stellungen des Vordergriffs einschließlich Umkehrpunkt keine Überschneidung zwischen Waffe und Figur oder zwischen Vordergriff und Kassette. Auch Abzug und Kassette gegen die Zielhaltung geprüft. Die Bilder zeigen die Blender-Probe. In Unreal 5.9 noch die eigenen Griffwerte anstelle der festen Gewehrwerte einsetzen, die Hand beim Magazinwechsel animieren, Material wie bei Patience einrichten und Aufhebebox, Anzeige und Zeitmarken im Spiel prüfen.

```sh
bash art-source/weapons/service/release.sh schleuse /tmp/dch-schleuse
```

## Patience · H7

[Vorn](bilder/waffen-patience-hero.webp) · [Seite](bilder/waffen-patience-side.webp) · [Übergabe mit sieben Kerben](bilder/waffen-patience-detail.webp) · [Achte Kerbe](bilder/waffen-patience-eighth.webp) · [In Spares Händen](bilder/waffen-patience-held.webp) · [Schulterblick](bilder/waffen-patience-player.webp) · [Ich-Perspektive](bilder/waffen-patience-hands.webp) · [Nachladen](bilder/waffen-patience-change.webp)

[Blender](../../art-source/weapons/patience.blend) · [Spieldatei](../../art-source/export/patience/SK_Patience.fbx) · [Maße und Zeitmarken](../../art-source/export/patience/Patience.json) · [Messwerte](../../art-source/export/patience/checks.json)

Entwurf 05 mit eigenen Teilen für Kasten samt Gurt, Verschluss, Abzug, Visier, Mantel, Kolben und Mündungsaufsatz. Eine Reihe im Kolben trägt sieben Messingkerben. Die achte, frischere Kerbe hat den eigenen Materialplatz `M_Patience_Eighth`. In Unreal dessen Deckkraftmaske mit `StoryMarks > 7.5` steuern. Bei Übergabe auf 7 setzen, später auf 8. Die Platte darunter ist geschlossen. In Blender sitzt der Regler im gleichnamigen Material, in allen drei FBX ist der Platz geprüft. Die Form bleibt im Koordinatensystem der Studie. Außenmaße 99,68 × 16,93 × 33,69 cm. Die drei Stufen haben 28.240, 13.838 und 5.031 Dreiecke. Vor dem Packen 2.690.012 Byte für fünf FBX, mit den beiden JSON-Dateien 2.698.104 Byte. Die [gemeinsame Maske](../../art-source/export/field/T_Service_Wear.png) kommt einmal mit 468.109 Byte hinzu. Die 18 vorhandenen Kacheln aus [Stock01](../../art-source/export/spare/helmet01-stock/) umfassen 546.716 Byte.

**Einbau.** Die Werte für `patience` stammen aus dem Spielstand `9aa661f`. 75 Schuss, 520 pro Minute nach dem Anlaufen. Die Schussbewegung dauert 0,10 s mit Auswurf nach 1/30 s. Das Nachladen dauert 2,90 s. Der Kasten löst sich nach 0,435 s und sitzt nach 2,088 s wieder fest. Für Boni die Zeiten proportional ändern. Die Spielzeit bei 72 % gilt auch zwischen zwei der 30 Bilder pro Sekunde. Die Anzeige vergleicht UV0.x mit `Fill` von 0 bis 1. Die Aufhebebox steht als `pickup_collision` mit Mittelpunkt und Halbausdehnungen in cm in der JSON. Als reine Überlappungsabfrage für liegende Beute anlegen.

**Anschlüsse.** Die Bezugspunkte in `ue_reference_sockets` sind in Unreal-Modellachsen angegeben. Mit dem inversen Ruhetransform des jeweiligen Knochens in lokale Punkte umrechnen. `Grip_R` auf `Weapon_R`, `Palm_L` auf `Foregrip_L`, `Stock` an `Shoulder_R` aus [modules/sizes.json](../../art-source/export/spare/modules/sizes.json). Die Bewegungslogik im Spielstand 9aa661f verwendet noch feste Gewehrwerte. Für den Einbau pro Waffe auch `MagTarget`, `Eject` und `Muzzle` übernehmen. `slots` ordnet Visier, Magazin, Haken und Siegel zu. Eigene Teile über die in `removable_bones` genannten Knochen ausblenden und Ersatz separat anbringen. Bei Austausch des Kastens den Ersatz mit dem bewegten Anschluss `Magazine` mitführen.

**Oberfläche.** Für beide Waffen dieselben linearen Stock01-Kacheln mit Wiederholung auf UV0 und Normalen im DirectX-Format. Die RGB-Kanäle der gemeinsamen Maske auf UV1 liefern Abplatzungen, Abrieb und Kratzer. Die RGB-Kanäle von `Contact` begrenzen den Effekt nach Kanten, Schmutz und Handkontakt. Das [Materialskript](../../art-source/weapons/service/patina.py) enthält die Mischungen. Die FBX liefern Geometrie, Farbwerte und Materialplätze. Materialgraph und Aufhebebox in Unreal 5.9 noch anlegen und dort testen. Alle drei Stufen nach erneutem Einlesen in Zielhaltung ohne Schnitt mit Spare in Set 01. Vier Bilder Schuss und 88 Bilder Nachladen nachgemessen. Die Bilder zeigen die Blender-Probe. Armbewegungen beim Magazinwechsel sind Aufgabe der Spielfigur.

**Watchbill.** `payload` bei (1, 0, 14) mit parallelen Achsen. Der Anschluss aus `f7de5e6` bringt den Waffenursprung auf (0, 0, 30) am Boden. Die Platte schneidet das Visier um 1,85 cm und den Sockel um 0,19 cm. Den Adapter aussparen oder versetzen und auch den hinteren Abschluss prüfen. Der Kasten hat in Ruhe 11,86 cm Bodenfreiheit. Beim Wechsel in der gelandeten Stellung reicht er 14,14 cm unter den Boden. Nur mit genügend Freiraum wechseln. Die Drohne selbst blieb unverändert.

```sh
bash art-source/weapons/service/release.sh patience /tmp/dch-patience
```

## Charakter-Editor · Kopf- und Haarprobe 01

[Blender](../../art-source/soldiers/face01/Face01.blend) · [Größen und Materialwerte](../../art-source/export/face01/Face01.json) · [Prüfung](../../art-source/export/face01/checks.json) · [Profil](bilder/face01-profile.webp) · [Geschlossener Helm A01](bilder/face01-helmet.webp)

| Kopf | Grundform | Kiefer, Wangen und Nase bei 100 % | Dazu Frisur und Farbe getauscht |
| --- | --- | --- | --- |
| F | [Lang](bilder/face01-f.webp) | [Lang](bilder/face01-f_shape.webp) | [Kurz](bilder/face01-f_alt.webp) |
| M | [Kurz](bilder/face01-m.webp) | [Kurz](bilder/face01-m_shape.webp) | [Lang](bilder/face01-m_alt.webp) |

| Teil | Dreiecke | Byte vor dem Packen, einschließlich Skelett |
| --- | ---: | ---: |
| [Kopf F](../../art-source/export/face01/SK_Face_F.fbx) | 47.688 | 1.935.564 |
| [Kopf M](../../art-source/export/face01/SK_Face_M.fbx) | 47.688 | 1.962.476 |
| [Kurz](../../art-source/export/face01/SK_Crop.fbx) | 15.272 | 567.116 |
| [Kurz unter Helm](../../art-source/export/face01/SK_Crop_Fit.fbx) | 880 | 172.908 |
| [Lang](../../art-source/export/face01/SK_Long.fbx) | 37.416 | 1.091.932 |
| [Lang unter Helm](../../art-source/export/face01/SK_Long_Fit.fbx) | 1.392 | 180.444 |
| Alle sechs FBX | | 5.910.440 |

**Einbau.** Die Köpfe ersetzen das alte Teil `SK_Spare_Head` vor dem Zusammenfügen in [Fit01](../../art-source/soldiers/fit01/build.py). Beide fertigen Grundkörper enthalten bereits den alten Kopf. In der vorliegenden Quelldatei bilden die ersten 1.269 Punkte sein eigenes, getrenntes Teil. Diese Nummern gelten nur vor einer Neuordnung beim Import. Die Körperformen auf die bisherigen Körperteile anwenden. Auf dem neuen Kopf `Jaw`, `Cheeks` und `Nose` unabhängig von 0 bis 1 wählen. Haare separat über `head` bewegen. Die Farben kommen aus `Pigment`, beim Haar mit `Tint` multiplizieren. Kein zusätzlicher Bildersatz. Bei geschlossenem A01 Kopf und offene Frisur ausblenden, Helm und bei Bedarf die zugehörige flache Fassung laden. Wegen der vollständig geschlossenen Schale kann man diese Haare auch ganz ausblenden.

**Nach dem Export geprüft.** Alle sechs Dateien verwenden dieselben 70 Knochen und die gleichen Ausgangsstellungen wie Spare. Die 20 Punkte der Halsnaht folgen auf beiden Seiten allein `neck_02`. Keine Körper- oder Gesichtsform verschiebt diese Punkte, auch beliebige Mischungen bleiben damit an der Naht deckungsgleich. 2.182 Körpervarianten von 155 bis 205 cm mit beiden Köpfen in Stand, Lauf, Hocke und Zielhaltung ergaben 17.456 Vergleiche mit 0 cm Abstand. Keine Dreiecke der Helmfrisuren schneiden die innere A01-Schale. Der geringste gemessene Abstand ihrer Punkte zur Schale beträgt kurz 2,82 cm und lang 2,49 cm. Schale und Helmfrisuren folgen demselben Knochen.

**Grenzen.** Nur eine technische Nahprobe in Blender. Haut und gebündelte Strähnen wirken noch stilisiert. Der Blick ist fest, die lange Frisur folgt starr dem Kopf. Keine Mimik, Haarbewegung, weiteren Detailstufen oder Prüfung gegen sämtliche Schulterplatten und Helme. Eine Messung in Unreal 5.9 steht aus. Die Größen gelten für die einzelnen FBX vor dem Packen.

Neubau und erneute Prüfung im Projektordner

```sh
bash art-source/soldiers/face01/probe.sh /tmp/dch-face01
```

## Brutmutter 04 · Eileib mit einer oder keiner durchscheinenden Lage

| Blick aus 1,70 m Höhe | Original | Nur Haut | Ganz geschlossen |
| --- | --- | --- | --- |
| Seitlich | [Bild](bilder/brutmutter-04-caveoriginal.webp) | [Bild](bilder/brutmutter-04-cavefront.webp) | [Bild](bilder/brutmutter-04-cavebaked.webp) |
| Eingang | [Bild](bilder/brutmutter-04-entranceoriginal.webp) | [Bild](bilder/brutmutter-04-entrancefront.webp) | [Bild](bilder/brutmutter-04-entrancebaked.webp) |

[Materialbibliothek](../../art-source/beetles/brood/MaterBudget.blend) · [Zuordnung und Formeln für Unreal](../../art-source/export/mater/MaterBudget.json) · [Maske](../../art-source/export/mater/T_Mater_Clutch.png)

Für die Nähe bevorzugt `front`. Nur die Außenseite der Haut lässt Licht durch. Alle Eier einschließlich des Eis zwischen den Greifern nutzen die Helligkeit aus `Wear.A`, Randfarbe und ein warmes Leuchten. Die Innenkörper und Kerne bleiben undurchsichtig. Auch Horn, Elfenbein und Harz verwenden keine Durchsicht mehr. Für Entfernung und niedrige Grafik `baked`. Die Verteilung der 178 Eier wird entlang der Flächennormalen mit dem Abstand und der Rundung des nächsten Eis verrechnet. Die Haut erhält damit die Tiefe als Farbe und Leuchten. Beim Bewegen der Kamera bleiben diese Eier auf der Haut stehen. Die feinen Fasern verwenden weiter `T_Mater_Lace`.

Die fünf Ersetzungen pro Variante über die Materialnamen aus der JSON vornehmen. Zwischen den beiden Stufen wechselt nur die Haut. Die neue 512 × 512 große Maske linear laden, UV0 mit der angegebenen Skalierung und Verschiebung verwenden. Die V-Achse ist in der Unreal-Formel schon gespiegelt. Die FBX, alle 55 Knochen, 19 Bewegungen und zwölf Plätze bleiben gleich. Die verdeckten Innenteile bleiben im Modell. Die Einsparung betrifft das mehrfache Zeichnen durchscheinender Flächen. Zusätzlich vor dem Packen 163.708 Byte für die Maske und 1.894 Byte für die Zuordnung. Die Bibliothek bleibt bei den Quellen. Das Erstellen der Materialien und die Zeitmessung in Unreal 5.9 stehen aus.

Neubau aus dem Projektordner mit der Originalhöhle aus dem unten genannten Weltstand.

```sh
bash art-source/beetles/brood/queen.sh /tmp/mater04 world
```

```sh
bash art-source/beetles/brood/queen.sh /tmp/mater04 budget
```

## Brutmutter 04 · Hängende Seidenmantis und Landung

[Im Eingang](bilder/brutmutter-04-entrance.webp) · [Seitlich in der Höhle](bilder/brutmutter-04-cave.webp) · [Sturzfilm](brutmutter-04.mp4) · [Hängend](bilder/brutmutter-04-hanging.webp) · [Seite](bilder/brutmutter-04-profile.webp) · [Schräg vorn](bilder/brutmutter-04-whole.webp) · [Vorn](bilder/brutmutter-04-frontal.webp) · [Oben](bilder/brutmutter-04-overhead.webp)

[Blender](../../art-source/beetles/brood/Mater.blend) · [Einbau und Maße](../../art-source/export/mater/Mater.json) · [Bewegungstest](../../art-source/export/mater/verification.json) · [Deckungstest](../../art-source/export/mater/cover.json) · [Neubau](../../art-source/beetles/brood/queen.sh)

**Form.** Die acht Beine greifen im Gewölbe an acht Stellen ins Wurzelwerk. Neue Hüftansätze, kantige Sehnen und schmale Fesseln tragen den Körper. Die spitzen Schalenbögen laufen über eine durchscheinende Haut mit einer feinen Faserschicht. Darunter liegen 178 unterschiedlich große Eier mit leuchtenden Kernen, die größeren mit eingerollten dunklen Körpern. Zwei kürzere Arme halten ein weiteres Ei. Die Sicheln sind verlängert. Der Kopf stammt aus der schmalen Probe mit den leuchtenden Schlitzen. Die Hüftplatten sind regelmäßiger als in der Zeichnung. Die Haltung an der Decke folgt den vorhandenen Wurzeln, die Beine sind dadurch stärker angewinkelt. In Ruhe am Boden 23,63 m lang, 13,03 m breit, 5,72 m hoch, unter dem Eileib 43 cm Luft.

**Sturz und Spielcode.** Die FBX enthalten die Bewegungen relativ zum Tier. Die Weltbewegung genau einmal über `drop.ue_world_matrices` in [Mater.json](../../art-source/export/mater/Mater.json) anwenden. 73 Stellungen für 30 Bilder/s, je vier Zeilen mit Verschiebung in der letzten Spalte, in Zentimetern für Spaltenvektoren. Für Unreals Zeilenvektoren transponieren. Weltursprung der Höhle bei (−2200, 1800, −2600) cm. Hängende Haltung über `placement.ue_world_matrix`. Nach der Landung steht der Ursprung des Tiers bei (−2905, 1800, −2600) cm, Blick Richtung −X.

| Bild | Sekunden | Ereignis in AS_Mater_Drop |
| ---: | ---: | --- |
| 0–12 | 0–0,400 | Kurzes Rucken bei festen Krallen |
| 12 | 0,400 | `h8_brood_release` einmal auslösen, alle vier `SM_Brut_Ringbruch` freigeben, die drei `SM_Brut_Deckungsfels` bleiben |
| 58 | 1,933 | Aufprall nach 1,533 Sekunden Fall |
| 72 | 2,400 | Beine abgefedert, Anschluss an Stand oder Sterben |

`drop.landing` enthält die projizierte Außenkontur, Bereiche der einzelnen Füße und die Ausdehnung unter zwei Metern Höhe. Der äußerste Rahmen einschließlich Sicheln reicht in Weltkoordinaten von X −3694,60 bis −1331,98 und Y 1149,32 bis 2452,43 cm. Das ist die Projektion des Körpers. Über Schadensfläche und Dauer entscheidet das Spiel. Bleibt der Ring stehen, trifft der Körper alle vier Teile zwischen Bild 32 und 51. Der Film zeigt eine eigene Vorschau der wegfliegenden Teile. Die endgültige Bewegung der Trümmer und das Auslösen im Spiel liegen bei Welt und Spielcode. Keine Änderungen an der Höhle.

**Deckung.** Die ursprüngliche Höhlenszene mit 442 Platzierungen in `brut.blend` blieb zwischen `2235ba9` und `8488550` gleich. Die beiden Höhlenfotos zeigen diese Umgebung mit zusätzlichem Licht. Für Film und gesonderten Test wurde der erneuerte Fels aus dem FBX von `8488550` geladen. Alle drei sichtbaren Stufen und die Kollisionshülle an den drei Orten aus `hoehle.json` geprüft. Fallen und Abfedern, Sterben und Stand mit vier Körperstufen an je 411 Zeitpunkten einschließlich halber Bilder. Keine Überschneidungen. Die Abstände zur Kollisionshülle betragen mindestens 19,15 cm am hinteren Felsen, 138,32 und 109,77 cm an den Seiten. An jedem Schutzpunkt in 12,5 m Entfernung zur Mitte bleibt ein Quader mit 84 × 84 × 205 cm frei. Mindestens 3,36 m Abstand zum Tier und über 9,5 cm zum äußersten sichtbaren Vorsprung des Felsens. Diese räumliche Prüfung deckt weder die Schadenslogik noch die Wege der Spieler ab.

**Bewegungen.** 55 Knochen, 19 Clips. Hängen, Hieb, Säurebogen, pulsierende Brut, Wurzeln, Absturz, Stand, Verfolgung, Stampfen, Ansturm, Feststecken, Spucken, Schrei, Sog, Schützen, Flut, letzter Ruf, Treffer und Sterben. Die Angriffe sind Bewegungen mit Zeitmarken. Säure, Wurzeln, Warnungen und Schilde werden im Spiel ergänzt. Verfolgung und Ansturm laufen auf der Stelle. Für die verwendete Schrittlänge bei einfacher Abspielgeschwindigkeit 74 bzw. 92 cm/s im Spiel vorwärts bewegen. Tempo und Bewegungen sind Vorschläge. Der Wechsel zwischen Clips und der Lauf durch den Raum sind in Unreal noch offen.

**Export und Grenzen.** 257.588 / 140.258 / 41.210 / 20.950 Dreiecke. 12.309.424 Byte für die vier Körper, 10.760.068 für die Bewegungen, 4.065.346 für 22 Bilder. Zusammen 27.134.838 Byte vor dem Packen. Blender-Datei mit eingebetteten Bildern separat 13.366.189 Byte. Beim Rückimport alle 1.109 ganzen Bilder je Detailstufe auf fremde Körperteile geprüft. Ausgenommen sind direkte Gelenkverbindungen außer den Lidern, die Verankerung der Brust im Leib, die beiden Greifer am Ei und starre Teile derselben Gruppe. Größte Unterschreitung der ebenen Bodenfläche 0,21 mm. Die fünf hängenden Bewegungen und der Sturz wurden auf der höchsten Stufe gegen das sichtbare Gewölbe geprüft. Die Haken dürfen in die vorgesehenen Wurzeln greifen. Die drei Deckungsfelsen wurden zusätzlich wie oben beschrieben geprüft.

Die FBX enthalten Materialplätze. Die Lichtwirkung in Blender ist in [glaze.py](../../art-source/beetles/brood/glaze.py) und [surface.py](../../art-source/beetles/brood/surface.py) festgelegt. Für Unreal die linearen Farbkarten mit der Verschattung aus `Wear.R` multiplizieren, G und B für dünne Kanten und Rippen nutzen. ORE enthält Umgebungsabschattung, Rauheit und Leuchtmaske. Die Normalen sind für DirectX ausgelegt. Bei `M_Mater_Veil` und `M_Mater_Capsule` Lichtdurchlass samt stärkerer Deckung bei flachen Blickwinkeln einstellen. `T_Mater_Lace` liefert Fasern, Trübung und Zellgrenzen in RGB. `Wear.A` steuert den Bernsteinverlauf in den Eiern. Innenkörper dunkel und Kern leuchtend anlegen. Durchsicht, Sortierung und Kosten der vielen übereinanderliegenden Eier in Unreal 5.9 sind ungeprüft. Gestaltung und Einsatz im Spiel bleiben zur Abnahme offen.

**Neubau.** Aus dem Repository mit lokal verfügbarem Weltstand `8488550` und Git LFS. Das Skript arbeitet im angegebenen eigenen Ausgabeordner. Die Abschnitte `world`, `model`, `images` und `film` sind auch einzeln aufrufbar. Die Blender-Szene der Welt stammt aus Blender 5.3.1 und wurde hier mit 5.2.1 nur eingelesen.

```sh
bash art-source/beetles/brood/queen.sh /tmp/dch-mater-04
```

## Brutmutter · Seidenmantis 03 als Körperprobe

[Schräg vorn](bilder/brutmutter-03-whole.webp) · [Seite](bilder/brutmutter-03-profile.webp) · [Vorn](bilder/brutmutter-03-frontal.webp) · [Oben](bilder/brutmutter-03-overhead.webp) · [Augen von unten](bilder/brutmutter-03-schlitz.webp) · [Statischer Körper](../../art-source/beetles/brood/SilkBody.blend) · [Maße](../../art-source/beetles/brood/SilkBody.json) · [Bewegliche Kopfprobe](../../art-source/beetles/brood/SilkStudy.blend) · [Prüfung der Kopfprobe](../../art-source/beetles/brood/SilkStudy-contacts.json)

**Zur Beurteilung der Form.** Die Seitenansicht von `seidenmantis-03.webp` gibt die Bodenhaltung vor. Vier Beinpaare tragen den Eileib, die beiden Sicheln stehen leicht versetzt. Zwei kurze Arme halten ein einzelnes Ei. Eigener Vorschlag für den Maßstab mit ausgefahrenen Sicheln rund 22,71 m lang, 11,46 m breit und 6,10 m hoch. Die Höhle ist mit etwa 40 m Breite und 20 m Höhe geplant. Der Platz für Felsen, Spieler und den Sturz bleibt im Spiel zu prüfen. Die Sicheln wirken im Profil kürzer, die Eier sitzen sichtbarer auf der Oberfläche und die Beine sind einfacher geformt als in der Zeichnung.

**Standprobe.** Alle acht Füße erreichen die Bodenebene. Der tiefste Punkt des Eileibs liegt 43,73 cm darüber, die Seide bei 46,29 cm und das tiefste Ei am Hinterleib bei 74,81 cm. 104 Paarprüfungen in Blender finden keine sich schneidenden Flächen zwischen den acht Beinen, beiden Sicheln, beiden kleinen Armen und dem Kopf sowie zwischen diesen Teilen und den Eiern am Hinterleib oder der Seide. Ausgenommen sind die gewollten Übergänge in Brust, Hinterleib und Hornbänder, das gehaltene Ei und die Schichten im Eileib selbst. Der statische Entwurf mit 457.528 Dreiecken belegt 10.713.478 Byte als Blender-Datei. Es gibt noch keine Deckenpose, Ganzkörperbewegung, Detailstufen oder Spielfassung. Die Gestaltung ist offen.

**Getrennte Kopfprobe.** Die Augen leuchten auch von unten als schmale Schlitze. Jede Kopfplatte bekommt einen anderen Ausschnitt und Verlauf der Risse. In der eigenen Datei mit 6.645.261 Byte bleiben Kopf und eine Sichel beweglich. 135.528 und 47.584 Dreiecke, 7.613.502 Byte im Testexport einschließlich Bildern und Bewegung. Nach erneutem Einlesen an 121 Zeitpunkten mit 20 bewegten Knochen blieben die Lider frei. Die gemessenen Kontakte liegen an den erlaubten Gelenken. Das gilt nur für die separate Probe. Die ältere Kopfprobe und ihre Exporte bleiben erhalten.

Neubau in einem eigenen Ordner. Der erste Befehl erzeugt die neue Kopfprobe dort als `Silk03.blend`, im Repository separat als `SilkStudy.blend` abgelegt. Ohne `study` erzeugt er die frühere Fassung. Der letzte Befehl baut den Körper aus der Kopfprobe im Ausgabeordner.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/build.py -- /tmp/dch-silk-study study
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/check.py -- /tmp/dch-silk-study
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/show.py -- /tmp/dch-silk-study
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/blockout.py -- /tmp/dch-silk-study
```

## Charakter-Editor · Passprobe mit Set 01 Mittel

[Sechs Körper](bilder/spare-fit01-line.webp) · [Vier Haltungen einschließlich Stand](bilder/spare-fit01-poses.webp) · [Maße und Größen](../../art-source/export/fit01/Fit01.json) · [Messwerte](../../art-source/export/fit01/checks.json) · [Form und Gelenke](../../art-source/soldiers/fit01/proportions.py)

**Ergebnis für ein geschlossenes Set.** Zwei Grundkörper im Unteranzug, weiblich und männlich, nutzen Spares vorhandenes Skelett. Derselbe Bestand an fünf Teilen von Set 01 ersetzt beim Anziehen alle fünf Grundkörperteile. Das hält Haut auch bei starken Änderungen aus dem Bild. Für offene Kleidungsstücke müsste die sichtbare Haut separat ausgeschnitten und geprüft werden. Der Test verändert weder Spares Spielfassung noch den Editor. Bestehende Köpfe, keine neue Haar- oder Gesichtsauswahl.

Dünn, schwer und muskulös sind drei frei mischbare Formziele von 0 bis 1. Die Rüstung nutzt dasselbe Verformungsfeld wie der Körper. Bei festen Platten wandert der Mittelpunkt vollständig mit, die Ausdehnung folgt zu zehn Prozent. Stoff und Riemen folgen ganz. Das gemeinsame Skelett steuert zusätzlich Körpergröße von 155 bis 205 cm ohne Helm sowie Schultern, Brust, Taille, Hüfte, Arme und Beine mit Werten von −1 bis +1. Alle Reglerwerte der sechs Beispiele stehen in `presets` in der Reihenfolge Geschlecht, Größe, Formziele und Knochenregler. `rest` und `moved` liefern die Matrizen aus der Grundstellung in die vier geprüften Haltungen. Beim Zielen dreht sich für kurze Arme die Schulter nach vorn. Die Waffe behält ihre Größe und beide Griffe. Die einheitliche Trefferkapsel am Ursprung ist eine Testannahme mit 42 cm Radius und 96 cm halber Höhe. Sie hängt nicht an den Größenreglern. Das Spiel muss die endgültigen Maße und die Behandlung beim Hocken festlegen.

**Rückimport.** 2.048 Kombinationen aller Endwerte einschließlich beider Grundkörper, 128 weitere Mischungen und die sechs abgebildeten Beispiele ergeben 2.182 Varianten. In Stand, Laufschritt, Hocke und Zielhaltung insgesamt 8.728 Prüfungen. Alle 160 Nahtpaare blieben geschlossen. Die Analyse der Farbmarkierung findet Haut am Grundkörper, keine an der angezogenen Figur. An beiden Griffen lag die größte Positionsabweichung unter 0,001 mm, ohne die Arme zu strecken. Die sechs fest eingerechneten Formen stimmen bis auf weniger als 0,001 mm mit den verstellbaren überein. Vier einzelne Haltungen sind kein Bewegungstest. Keine vollständige Prüfung auf Überschneidungen zwischen Platten, Stoff und Waffe. An der Schulter ist beim Anwinkeln stellenweise dunkler Stoff zu sehen. Keine Messung in Unreal 5.9.

**Auslieferung.** Beide Grundkörper zusammen belegen 2.805.960 Byte, die zwei verstellbaren Fassungen von Set 01 weitere 3.059.384 Byte. Die sechs zusätzlichen Vergleichsdateien `SK_A01_Fixed_1` bis `6` enthalten die drei Formziele und die Wahl des Grundkörpers fest eingerechnet, jeweils vor dem Zusammenfügen der fünf Teile. Körpergröße und Proportionen bleiben auch dort Knochenwerte aus dem jeweiligen Beispiel. Das umgeht den Verlust der Formziele beim normalen Zusammenfügen in Unreal. Sinnvoll erscheint, bei der Auswahl die Form einzurechnen und nur häufige Kombinationen vorzuhalten. Alle Werte sind ungepackte FBX ohne die bereits vorhandenen gemeinsamen Bilder von Spare.

| Sets | Verstellbar mit Grundkörpern in Byte | Sechs feste Beispiele je Set mit Grundkörpern in Byte | Zu prüfende Haltungen |
| ---: | ---: | ---: | ---: |
| 1 | 5.865.344 | 8.428.272 | 8.728 |
| 12 | 39.518.568 | 70.273.704 | 104.736 |
| 36 | 112.943.784 | 205.209.192 | 314.208 |

Nur Set 01 wurde gebaut. Für die Hochrechnung bleiben Größe und Prüfumfang pro Set gleich. Je Set müssen fünf Teile nach Material und Befestigung eingeordnet, beide Körperformen übertragen und die sechs Beispielkörper an Nähten, Schulter, Hand und Hüfte angesehen werden. Das sind 60 bzw. 180 Teile bei 12 bzw. 36 Sets. Im gemessenen Lauf kostete der automatische Aufbau der beiden verstellbaren Rüstungen 0,323 Sekunden und der Prüflauf nach dem Einlesen 11,269 Sekunden. Bildberechnung, manuelle Korrekturen und die Kosten im Spiel sind darin nicht enthalten.

Neubau und erneute Prüfung

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/soldiers/fit01/build.py -- /tmp/dch-fit01
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/soldiers/fit01/check.py -- /tmp/dch-fit01
```

## The Porter 02 · Ganzer Körper zur Beurteilung

[Vorlage](bilder/porter-vorlage.webp) · [Vorn](bilder/porter-02-full-front.webp) · [Seite](bilder/porter-02-full-side.webp) · [Schräg vorn](bilder/porter-02-full-old.webp) · [Kopf](bilder/porter-02-full-detail.webp) · [Rücken](bilder/porter-02-full-back.webp) · [Hinten](bilder/porter-02-full-rear.webp) · [Oben](bilder/porter-02-full-top.webp) · [Film](porter-02-full.mp4) · [Blender](../../art-source/beetles/porter/Porter02.blend) · [Export](../../art-source/export/porter02-full/Porter_02.json)

Die bisherige Spielfassung und die einzelne Frontprobe bleiben erhalten. Die neue Fassung hat sechs Beine mit je drei beweglichen Krallen, einen breiteren Kopf, zusätzliche Zähne und Wangenplatten. Schuppenreihen mit Kerben decken den Rücken ab. Rost und Dellen ziehen sich bis über die Beschläge. Feine Moospolster folgen den Spalten. Über dem beweglichen Übergang liegen jetzt gewölbte, frei auslaufende Schuppen. Die Reihen haben unterschiedliche Breiten und ausgebrochene Spitzen. Die schwarzen Falten an den Gelenken glänzen leicht, an den Krallen sitzt ein heller Abriebrand über dunkler Erde. Das Moos wächst noch in kleineren Inseln und der Kopf steckt in der Seitenansicht weiter unter dem Panzer als in der Vorlage. Die Entscheidung über die Gestaltung ist offen.

In Grundstellung rund 5,43 m lang, 4,56 m breit und 3,15 m hoch. Die Schwachstelle sitzt hinten zwischen zwei beweglichen Schilden, in Ruhe bei (−219, 0, 168) cm. Beim Feststecken nach dem Ansturm gehen die Schilde auseinander. Die sechs Beine und beiden Schilde lassen sich über die acht im Export genannten Knochen ausblenden. Für jedes davon liegt ein eigenes, wieder eingelesenes Bruchstück mit passendem Drehpunkt bei.

Vier Stufen mit 124.168 / 37.000 / 14.374 / 7.852 Dreiecken. 6.950.480 Byte für die vier Körper, 5.759.900 Byte für 13 Bewegungen sowie 3.168.290 Byte für 30 gemeinsam genutzte Bilder bis 512 × 512. Die acht losen Teile belegen 317.296 Byte. Zusammen **16.195.966 Byte** vor dem Packen, ohne Prüfberichte und die separate Blender-Datei mit 7.584.627 Byte. Für Kalk, Haut und Chitin entsteht eine dichte Höhenvorlage mit doppelter Kantenlänge. Die gemittelten Oberflächenrichtungen tragen Falten, Poren und Sehnen. Die geänderte Silhouette und die Kanten der Klauen brauchen zusätzliche Dreiecke. In Unreal die Farben mit `Wear` multiplizieren, für Kalk den Alphakanal als Moosmaske mit kleinen unregelmäßigen Rändern benutzen. ORM enthält Schatten, Rauheit und Metallanteil. Bernstein erhält sein Leuchten aus dem Farbbild. Die Bildnamen der Probe und des ganzen Tiers stimmen teilweise überein. In getrennte Ordner importieren.

Gleiche Grundstellung, Hierarchie und Namen der 51 Knochen wie bisher. 46 Gruppen tragen das Modell. Die Clips behalten Namen, Schleifen und Dauer, mit kürzeren Schritten. Für die Bewegung im Spiel die Geschwindigkeiten aus dem neuen Export verwenden. Der stumme Film zeigt drei Schrittfolgen, einen verlangsamten Biss und das Öffnen des Rückens. Die Bewegung läuft auf der Stelle.

Beim erneuten Einlesen aller vier FBX wurden 857 Zeitpunkte je Stufe geprüft, einschließlich der Zwischenbilder. Keine harten Durchdringungen zwischen getrennt beweglichen Gruppen, keine Berührungen zwischen verschiedenen Beinen. An den vorgesehenen Verbindungen dürfen weiche Flächen ineinandergreifen. Tiefster Punkt im gesamten Test rund 0,41 mm unter der Bodenebene. Die vier Berichte liegen beim Export. Die Prüfung umfasst keine starren Verbindungen innerhalb einer Gruppe, Übergänge zwischen Clips oder das Verhalten in Unreal 5.9.

Neubau in einen eigenen leeren Ordner

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/build.py -- /tmp/dch-porter-full whole
```

Die acht Bruchstücke bauen und prüfen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/fragments.py -- /tmp/dch-porter-full
```

Alle vier Stufen einzeln prüfen

```sh
for n in 0 1 2 3; do PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/check.py -- /tmp/dch-porter-full LOD"$n" || break; done
```

Bodenabstand unabhängig prüfen

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/lib/check_ground.py -- /tmp/dch-porter-full
```

Ansichten und Film

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/show.py -- /tmp/dch-porter-full
```

```sh
sh art-source/beetles/porter/reel.sh /tmp/dch-porter-full
```

## The Porter 02 · Probe für den ersten Boss

[Vorlage](bilder/porter-vorlage.webp) · [Vorderansicht](bilder/porter-02-front.webp) · [Erste Fassung](bilder/porter-0.webp) · [Probe aus derselben Kamera](bilder/porter-02-old.webp) · [Tor und Zangen](bilder/porter-02-detail.webp) · [Geschlossene Lider](bilder/porter-02-blink.webp) · [Bein](bilder/porter-02-foot.webp) · [Bewegung](porter-02.mp4) · [Blender](../../art-source/beetles/porter/PorterFront.blend) · [Maße](../../art-source/export/porter02/Porter_Front.json) · [Prüfung](../../art-source/export/porter02/contacts.json)

**Nur zur Beurteilung.** Die Probe zeigt Kopf, Brust und das linke Vorderbein des Tiers. Die übrigen fünf Beine, der hintere Körper mit Schwachstelle, Bruchstücke und kleinere Detailstufen fehlen. Der vollständige Porter in `beetle_porter` bleibt unverändert. Die Probe braucht eine gestalterische Freigabe. Unter anderem wirken die Moospolster gröber und die Beschläge glatter als in der Zeichnung.

Die schweren Flügelschilde und die Fußform folgen A3. Die Vorderansicht richtet sich nach dem eigenen Porter-Bogen. Das Tor besteht aus zwei durchgebogenen Metallflügeln, Scharnieren und aufgesetzten Beschlägen. Wulst, quer verlaufende Narben und Moos wachsen über den Rahmen. Die Warnfarbe ist abgeplatzt, die Ränder sind verrostet. Die Panzerplatten haben eigene Kiele, Kerben und abgesetzte Unterseiten. Kleinere Risse entstehen durch verzerrte Bruchlinien in der Oberfläche mit wechselnder Ausrichtung je Platte. Keine roten Flüssigkeiten.

Die Probe ist in Ruhe 2,88 m hoch. Maße in Zentimetern, vorwärts entlang +X. Die 51 Knochen stimmen in Namen, Hierarchie und Grundstellung mit der ersten Fassung überein. 13 davon tragen die Probe. Beide Lider, beide Zangen, Unterkiefer und drei Zehen bewegen sich einzeln. Die 13 Clips übernehmen Namen, Dauer, Schleifen und Bewegungsabläufe aus dem Projekt. Kopfausschlag, Schritte und das Einknicken beim Tod sind für die Probe begrenzt. Die Schrittlänge muss beim vollständigen Boss wieder auf seine Geschwindigkeit abgestimmt werden. Der stumme Film zeigt die 4,8 Sekunden lange Ruhebewegung mit 15 Bildern pro Sekunde. Die FBX enthalten 30 Bilder pro Sekunde.

| Bestandteil | Byte vor dem Packen |
| --- | ---: |
| `SK_Porter_Front.fbx` mit 183.896 Dreiecken | 5.683.804 |
| 13 Bewegungen | 5.755.292 |
| 27 eigene Bilder bis 768 × 768 | 7.791.984 |
| Drei geteilte Stahlbilder aus `spare/helmet01-stock` | 45.888 |
| Summe einschließlich Stahl | 19.276.968 |
| Separate Blender-Datei mit gepackten Bildern | 13.903.806 |

Die zehn Materialien der Studie sind in Blender eingerichtet. Die FBX enthalten Materialplätze. Die Bilder verwenden lineare Farben, DirectX-Normalen und ORM für Verschattung, Rauheit und Metallanteil. UV heißt `Stock`. Die Eckpunktfarbe `Wear` steuert die Helligkeit und ihr Alpha den Flechtenbewuchs. Die Größe ist kein Zielwert für die Spielfassung. Die Zusammenfassung der Materialien und die Prüfung in Unreal 5.9 stehen aus.

Nach erneutem Einlesen der FBX hat [check.py](../../art-source/beetles/porter/check.py) 857 Zeitpunkte einschließlich der halben Bilder geprüft. Keine harten Flächen verschiedener beweglicher Gruppen kreuzten sich. Gewollte Kontakte sind auf die weichen Gelenksitze direkt verbundener Teile begrenzt. Die Lider blieben frei. Die größte Abweichung unter dem Boden betrug 0,0842 mm. Auch die gemeinsame Bodenprüfung bestand. Innerhalb starrer Gruppen überlappen sich fest verbundene Teile wie Rahmen und Narbenwulst absichtlich. Die Prüfung umfasst weder die fehlenden Körperteile noch Übergänge zwischen Clips im Spiel.

Aus dem Projektordner in ein leeres Ausgabeverzeichnis bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/build.py -- /tmp/dch-porter02
```

Bewegliche Teile nach dem Export prüfen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/check.py -- /tmp/dch-porter02
```

Bodenabstand zusätzlich prüfen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/lib/check_ground.py -- /tmp/dch-porter02
```

Ansichten ausgeben

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/porter/show.py -- /tmp/dch-porter02
```

Bewegungsfilm ausgeben

```sh
sh art-source/beetles/porter/reel.sh /tmp/dch-porter02
```

## Stahl der Rettungsdrohne und der beiden Helmproben

[Rotoren und geschlossene Klappe](bilder/drohne-flight.webp) · [Nahansicht der Klappe](bilder/drohne-aid.webp). Die älteren Helmbilder weiter unten zeigen die Form vor der Stahlkorrektur. In den Blender-Dateien sind die korrigierten Bilder eingebettet.

[stock.py](../../art-source/soldiers/helmet01/stock.py) trennt feine parallele Bürstspuren von Öl und Schmauch. Letztere ändern Farbe und Rauheit, nicht die Richtung der Schleifspuren. An der Drohne steuert ausschließlich die Kantengewichtung den Stahlabrieb. Dadurch wird aus dem Relief im Metall kein breiter heller Streifen. Die Rotornaben haben in der Nahansicht 32 Segmente, die Schrauben auf Nabe und Klappe 18. Die beiden dunklen Flecken am Heck waren durchstehende Ecken der inneren Gummiplatte. Sie liegt jetzt unter der Hülle. Runde Einsätze mit 24 Randsegmenten folgen der Wölbung. Auf fast ebenen Flächen entfallen überflüssige Kanten. Die vier Bewegungen und Anschlüsse bleiben gleich.

Die drei Stahlbilder wurden mit dem unten beschriebenen Bau von Stock01 erzeugt und im gemeinsamen Bilderordner ersetzt. Nur diese drei von 24 Grundbildern haben sich geändert. Beide Helme neu gebaut, erneut importiert und bei identischer Kamera und Beleuchtung mit den vorherigen Fassungen verglichen. Die übrige Spielrüstung liest `T_Spare`, die bisherigen Waffen lesen `T_Field` oder `T_Prism_Surface`. Ihre Blender-Dateien und Bilder bleiben unverändert.

## I6b · Rettungsdrohne mit Serum

[Flugkamera](bilder/drohne-flight.webp) · [Serumgabe](bilder/drohne-aid.webp) · [Vorderansicht](bilder/drohne-front.webp) · [Bewegungen](drohne.mp4) · [Blender](../../art-source/drone/Rescue.blend) · [FBX](../../art-source/export/drone/SK_Rescue.fbx) · [Maße und Drehpunkte](../../art-source/export/drone/Rescue.json) · [Prüfbericht](../../art-source/export/drone/contacts.json)

Vorlage ist `_bmad-output/interface/gespraech-drohne/bilder-roh/drohne.png` aus dem Projekt bei `499221f`. Die Ansicht von hinten oben ist für den selbst gesteuerten Flug gedacht. Die Größe ist ein eigener Vorschlag. Mit angelegtem Greifer ist das Modell 44,94 cm lang, 64,13 cm breit und 26,74 cm hoch. Die Längsachse zeigt nach +X, die Kufen stehen auf Z = 0. Die große Glasampulle ist der Vorrat. Der Greifer trägt eine einzelne Dosis. Beide leuchten bernsteinfarben. Die rostrote Farbe gehört ausschließlich zur Lackierung.

| Datei oder Gruppe | Dreiecke | Byte vor dem Packen |
| --- | ---: | ---: |
| Nahansicht `SK_Rescue.fbx` | 39.200 | 1.217.756 |
| Mittlere Entfernung `SK_Rescue_LOD1.fbx` | 16.776 | 594.572 |
| Große Entfernung `SK_Rescue_LOD2.fbx` | 8.500 | 386.348 |
| Vier Bewegungen | | 516.208 |
| Alle sieben FBX | | 2.714.884 |
| 15 Grundbilder aus der Rüstung, gemeinsam genutzt | | 524.012 |
| Zusammen mit den Grundbildern | | 3.238.896 |

[Modell](../../art-source/drone/model.py) und [Formen](../../art-source/drone/forms_drone.py) ergeben zehn getrennte Teile an elf Knochen einschließlich `root`. Die vier Rotoren drehen paarweise gegenläufig um ihre eigene Hochachse. Die Schutzringe stehen fest. [Bewegungen](../../art-source/drone/flight.py) laufen mit 30 Bildern pro Sekunde. Alle Clips haben einen zusätzlichen Endpunkt.

| Bewegung | Dauer | Verwendung |
| --- | ---: | --- |
| `AS_Rescue_Hover` | 2 s | Wiederholbares Schweben mit leichtem Wippen um 12 cm über dem Ursprung |
| `AS_Rescue_Bank` | 2 s | Wiederholbare Neigung nach beiden Seiten und vorn |
| `AS_Rescue_Land` | 1,5 s | Absenken auf beide Kufen und Auslaufen der Rotoren |
| `AS_Rescue_Serum` | 3 s | Klappe öffnen, Schlitten ausfahren, Greifer abwinkeln, Dosis absenken und alles wieder einziehen |

Für die Landung den Ursprung auf der Zielfläche platzieren. Die eigentliche Flugstrecke steuert das Spiel. Der Kontaktpunkt der Dosis liegt beim tiefsten Stand rund 25,5 cm hinter dem Ursprung, bei X = −25,51, Y = 0 und Z ≈ 0,035 cm. Die Mitte der Serumbewegung bei 1,5 s ist der visuelle Übergabepunkt. Die Länge des Clips legt keine Tastendauer fest. Tod, Steuerung, E halten, Serverentscheidung und Aufstehen gehören zur Programmierung aus I6b. Die bisherige Drohne ist von der Projektleitung für den Einbau freigegeben. Die abschließende Sichtprüfung durch den Nutzer und der Import in Unreal 5.9 stehen aus.

[Oberflächen](../../art-source/drone/finish.py) verwenden die bereits vorhandenen linearen [Grundbilder von Spare](../../art-source/export/spare/helmet01-stock/) für Ceramic, Paint, Rubber, Steel und Brass. Jeweils `T_Stock_<Name>_C`, `_N` in DirectX-Richtung und `_ORM` für Schatten, Rauheit und Metallanteil. UV-Kanal `Stock` kacheln, Rot aus der Eckpunktfarbe `Wear` steuert den Kantenabrieb. Glas, Serum, Leuchten und kleine Blasen haben eigene Materialplätze. Die Blender-Datei enthält die gepackten Bilder und den Materialaufbau. FBX enthält die Materialplätze. Keine zweite Kopie des Bildersatzes erforderlich.

[Prüfung](../../art-source/drone/check.py) nach dem Rückimport in Blender mit 514 Zeitpunkten je Detailstufe einschließlich halber Bilder. Geprüft sind Dreiecke, Drehpunkte, Zuordnung der Teile und Materialien, Flugdrehungen, Schleifen, Übergänge, Bodenkontakt und Überschneidungen zwischen den zehn Teilen. Keine Durchdringung zwischen diesen Teilen gemessen. Nicht erfasst sind interne Überlappungen innerhalb eines starren Bauteils, Zeitpunkte zwischen den Messungen oder Kontakte mit Figuren und Gelände im Spiel.

Aus der Projektwurzel mit Blender 5.2.1 neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/drone/build.py -- /tmp/dch-i6
```

Drei Stufen und vier Bewegungen prüfen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/drone/check.py -- /tmp/dch-i6
```

Drei Standbilder erzeugen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/drone/show.py -- /tmp/dch-i6
```

Stummen Bewegungsfilm mit Blender und FFmpeg erzeugen

```sh
sh art-source/drone/reel.sh /tmp/dch-i6
```

## Seidenmantis 03 · Kopf und rechter Bildausschnitt mit einer Fangkralle

[Spielerblick](bilder/brutmutter-03-player.webp) · [Kopf und Sichel](bilder/brutmutter-03-both.webp) · [Bewegung aus zwei Winkeln](brutmutter-03.mp4) · [Blender](../../art-source/beetles/brood/Silk03.blend) · [Maße und Gelenke](../../art-source/export/brood03/Silk03.json) · [Kontaktprüfung](../../art-source/export/brood03/contacts.json)

Vorlage ist der obere Teil von `_bmad-output/concept-art-figuren/seidenmantis-03.webp` mit der Entscheidung „Seidenmantis · großer Eileib“ auf `origin/main` bei `e23aff0`. Kopf und ein Fangarm sind getrennte Proben. Der Abstand zwischen ihnen lässt den Platz für die fehlende Brust frei. Es gibt keinen Körper, keine übrigen Gliedmaßen und keine Verankerung. Der Maßstab ist vorläufig. Der Kopf reicht mit Fühlern in Ruhe von 2,99 bis 5,48 m Höhe. Die gesamte angewinkelte Fanggliedmaße misst quer rund 5,95 m. Die Nahkamera steht auf 1,70 m. Die Schlitzpupillen, die feinen Taster und Fühler und der etwas breitere, im Ruhezustand sichtbare Bernsteinschlund sind eigene Vorschläge. Gegenüber der ersten Probe ist der Kopf schmaler und länger, die Augen sind kleiner und die flachen Schuppen laufen in einen Kamm aus. Die vier getrennten Kieferspitzen stehen etwas weiter auseinander als im Entwurf. Die Kameras sind unverändert. Die Freigabe steht aus.

[sculpt.py](../../art-source/beetles/brood/sculpt.py) erzeugt gebogene, gekielte Platten, eine Sichel mit 15 nach innen gerichteten Zähnen und die getrennten Teile des Gesichts. [surface.py](../../art-source/beetles/brood/surface.py) erzeugt für Panzer, Horn, Gelenkhaut, Bernstein, Augenoberfläche, Pupille und durchscheinende Sichelzähne jeweils eigene lineare Farbe, DirectX-Normalen und eine Karte mit Verschattung, Rauheit und Leuchtanteil. Die größten Bilder haben 512² Pixel. UV `Stock` steuert die Wiederholung. Die Eckpunktfarben `Wear` steuern Vertiefungen, dünne durchscheinende Ränder und erhabene Kiele. Die Zähne werden zur Spitze hin heller. Der Schlund ist eine modellierte Höhle mit Falten und einem Leuchtorgan. Querlinien, Poren und die Kanten der Risse entstehen durch Normalenkarten. Sie ändern die Spiegelung, die Risse brechen die Silhouette nicht auf. Keine roten Innenteile oder Flüssigkeiten. Shader in der Blender-Datei, Materialplätze im FBX. Die Übertragung der Materialien nach Unreal 5.9 ist offen.

| Umfang | Dreiecke | Byte vor dem Packen |
| --- | ---: | ---: |
| Kopf | 135.528 | 3.398.988 |
| Ein Fangarm mit Sichel | 47.584 | 1.245.836 |
| 21 gemeinsame Bilder | | 2.501.642 |
| Testbewegung | | 224.860 |
| Zusammen | 183.112 | 7.371.326 |

Die zwei FBX teilen sich 21 Knochen einschließlich Wurzel. [motion.py](../../art-source/beetles/brood/motion.py) bewegt Kopf, Ober- und Unterlider, zwei Kieferpaare, zweiteilige Taster und Fühler sowie Oberarm, Unterarm und Sichel. Die zwei Sekunden lange Probe hat 60 Schritte bei 30 Bildern pro Sekunde und ein identisches Schlussbild. Der Film zeigt sie zweimal aus unterschiedlichen Blickwinkeln. Die Bewegung ist eine Passprobe, kein fertiger Angriff.

[check.py](../../art-source/beetles/brood/check.py) importiert Modelle und Bewegung zurück, vergleicht Drehpunkte, prüft die Schleife und untersucht die bewegten Dreiecke zu 121 Zeitpunkten einschließlich halber Bilder. Kontakte mit dem direkt übergeordneten Teil sind nur innerhalb der angegebenen Gelenkbereiche erlaubt. Die Ansätze stecken dort im Nachbarteil. Keine Überschneidungen zwischen getrennt bewegten Teilen außerhalb dieser Ansätze. Auch die Lider bleiben frei. Nicht geprüft sind Überschneidungen innerhalb einer starren Gruppe, Bewegungen zwischen den Messzeitpunkten, spätere Angriffe oder ein vollständiger Körper.

Aus der Projektwurzel mit Blender 5.2.1 neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/build.py -- /tmp/dch-silk03
```

Bewegung und Abstände prüfen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/check.py -- /tmp/dch-silk03
```

Beide Standbilder rendern

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/beetles/brood/show.py -- /tmp/dch-silk03
```

Film mit Blender und FFmpeg erzeugen

```sh
sh art-source/beetles/brood/reel.sh /tmp/dch-silk03
```

## Planrechnung für die neue Rüstungsqualität

Der Vorschlag nimmt die erste Helmprobe aus `4021e91` als gemessene Grundlage. Die dichte Nahprobe `d31269f` ist eine mögliche Vorlage für die Übertragung von Stichen, Schrauben, Dichtungen und Kanten auf Normalenbilder. Die Schale oben glätten und Filter kürzen, falls die Serie freigegeben wird. Noch keine Umsetzung. Die alten Grenzen von 1,5 MB und 30.000 Dreiecken betreffen die alte Lieferung.

| Zusammen getragene Teile | Dreiecke | Je Normalenbild und Maske | Geschätzte Byte mit Bildern |
| --- | ---: | ---: | ---: |
| Helm | 12.916 | 512 × 512 | 862.891 |
| Brust und Schultern | 18.000 | 1024 × 512 | 1.394.458 |
| Handschuhe | 7.000 | 512 × 256 | 581.859 |
| Beine | 13.500 | 1024 × 512 | 1.231.795 |
| Stiefel | 7.500 | 512 × 256 | 548.916 |
| Taschen und Holster | 1.036 | gemeinsam | im gemeinsamen Bestand |
| Gesamt | 59.952 | | 4.619.919 plus gemeinsamer Bestand |

Brust und Beine haben die größte sichtbare Fläche. Der Helm erhält wegen der häufigen Nahansicht die höchste Bilddichte. Eine Nahstufe pro Teil. Aus der Differenz des ursprünglichen Helms und der ersten Helmprobe ergeben sich 26,37 zusätzliche Byte je weiterem Dreieck. Das Skript rechnet diesen Zuwachs auf die gemessenen FBX der fünf Teile und skaliert die komprimierten lokalen Bilder mit der Pixelzahl. Die Schätzung enthält keinen Abschlag für identische Teile. Ein gemeinsamer Bestand aus fünf Grundkörperteilen, Taschen, Holster, alten Grundbildern und den acht neuen Werkstoffen kostet einmal 7.852.355 Byte. Riemen, Beschläge und wiederkehrende Filter lassen sich gegebenenfalls ebenfalls teilen. Zusätzliche Dateien für separat austauschbare Teile können die Kosten erhöhen.

| Rüstungen | Nur Rüstungen | Mit gemeinsamem Bestand |
| ---: | ---: | ---: |
| 1 | 4,62 MB | 12,47 MB |
| 12 | 55,44 MB | 63,29 MB |
| 36 | 166,32 MB | 174,17 MB |

Die Rechnung beschreibt FBX und PNG vor dem Packen ohne Arbeitsdateien oder Animationen. Unreal kann andere Größen liefern. Anzahl und Budget bleiben bis zur Paketmessung offen.

```sh
python3 art-source/soldiers/near_budget.py
```

## Helm 01 Mittel · Nahprobe aus 50 Zentimetern

[Zeichnung](../concept-art-figuren/3d/spare/vorlage.webp) · [Vorige matte Probe](bilder/spare-close01-before.webp) · [Neue Nahprobe](bilder/spare-close01-hero.webp) · [An der Figur aus 3 m](bilder/spare-close01-body.webp) · [Futter von unten](bilder/spare-close01-under.webp) · [Rückseite](bilder/spare-close01-rear.webp)

[Blender-Datei](../../art-source/soldiers/helmet01/Close01.blend) · [Sieben Exporte und Messwerte](../../art-source/export/spare/helmet01-close/Close01.json)

Die Schale hat einen flacheren Deckel, eine abgesetzte Stirnplatte mit Dichtung und einen gefassten Schirm. Die Schrauben haben Unterlegscheiben und Innensechskant. Die getönte Scheibe hat 3,2 mm Wandstärke und einen eigenen dunklen Schirm dahinter. Unter dem Kinn liegen ein gepolsterter Saum, Leder und einzelne Stiche. Die rote 01, die Messingringe, die kleinen roten Markierungen am Filterverschluss und die Form der Lüftungsgitter sind eigene Vorschläge. Der Helm wirkt in der Zeichnung kantiger, die Filter sind dort kompakter. Die Freigabe steht aus.

[close_forms.py](../../art-source/soldiers/helmet01/close_forms.py) erzeugt die Profile. [close.py](../../art-source/soldiers/helmet01/close.py) baut, exportiert und prüft das Modell. Die Helmschale mit Halsanschluss trägt das bekannte Skelett. Visier, Kinnschutz, beide Drehgelenke und beide Filter sind sechs einzelne Anbauteile. Die Positionen in Zentimetern und die Einbaulage relativ zum Kopfknochen liegen in der JSON-Datei. Geprüft sind die Drehungen um jeweils 0,58 Radiant, der Anschluss am Hals, die Grenzen im Stand und der Rückimport aller sieben FBX in Blender. Dabei wichen die Eckpunkte um höchstens 0,000032 cm ab. Die Prüfung umfasst keine Bewegungsreihe mit allen Rüstungsteilen.

Die acht Werkstoffe verwenden die 24 Grundbilder aus [helmet01-stock](../../art-source/export/spare/helmet01-stock/). Metallanteil nur auf blankem Stahl, Messing und an abgeplatzten Lackstellen. UV0 liest aus einer eigenen 2048²-Maske die Verschattung, Krümmung, den Abrieb und die Farbe der Markierungen. UV1 legt Körnung und Strichrichtung fest. Die 4² große neutrale Normalenkarte hält die Materialschaltung kompatibel. Die Formdetails entstehen im Modell. Die Glasparameter stehen unter `stocks.Visor` in der JSON-Datei. In der Blender-Datei sind alle Bilder eingebettet.

| Vor dem Packen | Vorige matte Probe | Neue Nahprobe |
| --- | ---: | ---: |
| Dreiecke am Helm | 12.916 | 63.176 |
| FBX zusammen | 601.612 B | 1.938.020 B |
| Eigene Bilder | 385.217 B | 1.120.431 B |
| Helm mit eigenen Bildern | 986.829 B | 3.058.451 B |
| Gemeinsam genutzte Bilder | 686.874 B | 686.874 B |
| Insgesamt | 1.673.703 B | 3.745.325 B |

Die bisherige Spielausrüstung bleibt unverändert. Die Probe enthält eine Nahfassung ohne weitere Detailstufen. Das Größenbudget ist offen. Der Aufwand für die zusätzlichen Teile, das Glas und die Materialplätze sowie die Paketgröße in Unreal 5.9 sind noch ungemessen.

Aus der Projektwurzel mit Blender 5.2.1 neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/helmet01/close.py -- /tmp/dch-close01
```

[show_close.py](../../art-source/soldiers/helmet01/show_close.py) setzt die sieben FBX wieder zusammen. Die Kamera liegt 50 cm vor dem Auftreffpunkt des mittleren Sichtstrahls. Zum Vergleich steht die vorige matte Probe unter identischem Licht am selben Ort. Bei der Figur beträgt der Abstand zum Mittelpunkt der Standpose 300 cm. Der Rest der Figur ist die bisherige Rüstung 01 Mittel.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/helmet01/show_close.py -- /tmp/dch-close01 /tmp/dch-close01/view full
```

## Helm 01 Mittel · matte Werkstoffe und einzelne Anbauteile

[Vorlage](../concept-art-figuren/3d/spare/vorlage.webp) · [Erste Probe](bilder/spare-helm01-new-hero-paint.webp) · [Matte Probe](bilder/spare-stock01-hero.webp) · [Vorn](bilder/spare-stock01-face.webp) · [Seite](bilder/spare-stock01-side.webp) · [Hinten](bilder/spare-stock01-rear.webp) · [Fünf Einzelteile](bilder/spare-stock01-parts.webp)

[Blender-Datei](../../art-source/soldiers/helmet01/Stock01.blend) · [Export und Messwerte](../../art-source/export/spare/helmet01-stock/Stock01.json)

Die neue Probe verwendet die Geometrie und die übertragenen Normalen der ersten Helmstudie. Die vier Außenansichten der beiden Proben benutzen dieselbe Beleuchtung und Kamera in Cycles. Die Zeichnung zeigt den Helm nur klein. Die rote 01, das vorgezogene Kinn und die Filterform bleiben eigene Gestaltungsvorschläge. Die Schale ist runder als in der Vorlage. Die Freigabe für weitere Teile steht aus.

### Materialaufteilung

Nach dem Verfahren der Weltprobe aus `4d97a50` erhält jeder Werkstoff eine eigene kachelbare Farbe, Normalen und ORM. [stock.py](../../art-source/soldiers/helmet01/stock.py) erzeugt dafür eigene Strukturen. Keramik hat Poren, Lack eine unregelmäßige feine Körnung, Stahl gerichtete Schleifspuren, Messing Drehriefen, Gummi Rippen, Gewebe gekreuzte Fäden und Leder Falten. Das dunkle Visier hat einen schwachen Wischfilm. Gewebe und Leder liegen innen und sind von außen kaum zu sehen. Für künftige Rüstungen, Waffen und Gegner gilt diese Trennung der Grundmaterialien und der Abriebmasken ebenfalls.

Die 24 Grundkarten mit 128² bzw. 256² Pixeln sind lineare Daten, auch die Farbe. UV1 `Surface` legt die Wiederholungen fest. Rot, Grün, Blau der ORM-Karten steuern Verschattung, Rauheit und Metallanteil. Nur Stahl und Messing sind Metall. Bei den lackierten Stahlfiltern kommt an abgeplatzten Stellen Stahl zum Vorschein. Die Rauheit bleibt bei mindestens 0,62 und am Visier bei mindestens 0,46. Es gibt keine zusätzliche glänzende Deckschicht.

UV0 `Bake` liest die vorhandene lokale DirectX-Normalenkarte aus `../helmet01-study/T_H01_N.png` sowie die neue `T_H01_Contact.png`, je 512² Pixel. Ihre vier Kanäle enthalten Verschattung mit Fugenschmutz, Krümmung, Abrieb und die rote Kennzeichnung. Die Maske legt Gebrauchsspuren an die Stirnschrauben, exponierte Kanten, Filterverschlüsse und Kinnplatte. Schmutzige Fugen, Stoff, Glas und Keramik bleiben auch bei Abrieb metallfrei.

### Montage und Größe

Schale und Halsanschluss bleiben am Skelett. Visier, Kinnschutz und beide Filter sind eigene statische Modelle mit lokalem Drehpunkt. Die fünf Teile haben zusammen dieselbe Dreieckszahl wie die erste Probe. `Stock01.json` enthält die Einbaupositionen in Zentimetern und die Matrizen relativ zum Kopfknochen in Blender. Der hintere, verdeckte Teil des früher umlaufenden Visiers bleibt als Dichtung an der Schale. Weitere Anbauteile sollen ebenso getrennt aufgebaut werden.

| Umfang | Byte vor dem Packen |
| --- | ---: |
| Fünf FBX zusammen | 601.612 |
| Eigene Normalenkarte und Kontaktmaske | 155.390 + 229.827 |
| Helm einschließlich eigener Bilder | 986.829 |
| Acht wiederverwendbare Grundmaterialien zusammen | 686.874 |
| Helm einschließlich eigener und gemeinsamer Bilder | 1.673.703 |
| Helm und vier bisherige Rüstungsteile ohne gemeinsame Bilder | 2.230.269 |
| Gesamte Mischprobe mit beiden Sätzen gemeinsamer Bilder | 8.340.748 |

Die vier bisherigen Teile verwenden noch den älteren Bildersatz mit 5.423.605 Byte. Das ist keine Hochrechnung für die Serie. Die Rüstung kommt auf 29.348 Dreiecke, davon 12.916 am Helm. Die getrennten Teile und Materialplätze können zusätzliche Zeichenaufrufe verursachen. Paketgröße, Anbindung an Unreal 5.9 und Laufzeit sind offen.

[modules.py](../../art-source/soldiers/helmet01/modules.py) prüft beide Kopfdrehungen in der Blender-Quelle, liest alle fünf Exporte zurück und vergleicht Skelett, Naht, Bildkoordinaten, Materialplätze, Dreiecke und zusammengesetzte Form mit der ersten Probe. Maximale Abweichung der Eckpunkte 0,000032 cm. Die übrigen Teile und der bisherige Spielexport bleiben unangetastet.

Aus der Projektwurzel mit Blender 5.2.1 auf Basis der ersten Helmprobe neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/helmet01/modules.py -- /tmp/dch-stock01
```

Die fünf Ansichten der erneut eingelesenen Teile erzeugen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/helmet01/show_stock.py -- /tmp/dch-stock01 /tmp/dch-stock01/view full
```

## Marksman Prism 4× auf Linie · Einzelprobe

[Nahaufnahme vorn](bilder/waffen-prism-front.webp) · [Okular](bilder/waffen-prism-back.webp) · [Auf dem Gewehr](bilder/waffen-prism-mounted.webp) · [Hof ohne Vergrößerung](bilder/waffen-prism-field.webp) · [Blick hindurch](bilder/waffen-prism-aim.webp)

Eigener Entwurf für 01 Linie aus [arsenal.blend](../../art-source/weapons/arsenal.blend). Der helle Keramikmantel, das rote Band, der schräge Blendschutz und die Messingringe sind Gestaltungsvorschläge. Zwei Klemmen mit Schrauben, zwei geriffelte Stellräder und getrennte, gewölbte Gläser mit Beschichtung. Die abgeriebenen Kanten, Kratzer, Staub und Fingerspuren teilen sich eine Kachel. Keine Bauteile aus dem Interface übernommen. Die Freigabe für weitere Visiere steht aus.

| Datei in [prism-study](../../art-source/export/prism-study/) | Dreiecke | Byte |
| --- | ---: | ---: |
| `SM_MarksmanPrism.fbx` für die Außenansicht | 20.532 | 504.988 |
| `SM_MarksmanPrism_Aim.fbx` für die feste Zielkamera | 37.466 | 889.996 |
| `T_Prism_Surface.png` mit 512 × 512 Pixeln für beide Modelle | — | 437.401 |
| Beide Modelle und das Bild vor dem Packen | — | 1.832.385 |

[Messwerte](../../art-source/export/prism-study/Prism.json) und [Blender-Quelle](../../art-source/weapons/prism/MarksmanPrism.blend). Die beiden Fassungen wechseln sich ab. Die Zielansicht hat einen feineren Augenring, zusätzliche innere Ringe, einen eigenen Träger für das vergrößerte Bild und das gezeichnete Zielzeichen als Geometrie. Hinter dem Okular verdeckte Bauteile sind dort teilweise entfernt. Zum Drehen und in der Außenansicht immer die vollständige Fassung benutzen. Beide Modelle sind für eine Serienproduktion noch vergleichsweise aufwendig.

### Verbindung und Darstellung

- Referenz für Platz und Zielbild ist der Stand `1fa7acd` unter `_bmad-output/interface/ansehen`. Der in der Galerie verschobene Punkt für das Visier wurde zurück in die lokalen Koordinaten des Entwurfs 01 gerechnet und an die Oberfläche gesetzt. Der Fuß sitzt bei (8,425 / 0 / 10,8) cm. Die Position gilt nur für Linie. Das ältere `SK_Rifle` ist ein anderes Gewehr mit festem Aufsatz.
- UV0 `Surface` liest die gemeinsame Kachel ohne sRGB. Rot steuert Abrieb, Grün Staub und Fingerspuren, Blau Kratzer. UV1 `Response` speichert Metallanteil und Rauheit in Blender. In Unreal die V-Richtung prüfen. Die Punktfarbe `Alloy` enthält den Grundton und im Alpha die Reibstellen. Die Materialplätze für Gehäuse und Linse sind getrennt.
- Die Zielkamera schaut entlang +X. `M_PrismField` zeigt den vierfach vergrößerten Ausschnitt. `Chevron` und `Etching` liefern die rote Spitze und die dunklen Striche. Die Vorschau rendert denselben Läufer aus identischer Position mit zwei Bildwinkeln. Der Hof ist die eigene projizierte Konzeptzeichnung. Die Vergrößerung entsteht durch die zweite Kamera. In der Zielansicht ist die Brechung am Glas dafür reduziert. Die Bilder sind Cycles-Proben. Kamerawechsel, Materialaufbau, Leistung und Größe im fertigen Spiel sind in Unreal 5.9 noch offen.
- Beide FBX wurden zurückgelesen. Geprüft sind Dreiecke, Skalierung, Farb- und Bildkoordinaten, Materialplätze, Lage der Projektionsfläche und neun Kontaktpunkte auf dem Gewehr. Der Vergleich benutzt die eingelesenen FBX. Die übrigen Waffen und Rüstungen sind unverändert.

### Für die weiteren Modelle vorgemerkt

An jeder Waffe eigene Ansatzpunkte für Visier, Magazin, Anhänger und Siegel vorsehen. Visier und Magazin bleiben einzelne Teile. An jedem Rüstungsteil Platz und Ansatzpunkte für kleine Einbauten vorsehen. Die Messpunkte in `interface/ansehen/modelle/info.json` dienen als Orientierung. Die Erlaubnis zum Abnehmen im Spiel ist eine getrennte Entscheidung. Eigene Arme und Waffenansichten für die Ich-Perspektive sowie Bewegungen zum Hinlegen bleiben offen.

### Erneut bauen

Aus der Projektwurzel mit Blender 5.2.1 der Reihe nach ausführen. Die Vergleichsbilder benötigen außerdem die vorhandenen Quellen von Linie und Läufer sowie den Innenhof.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/weapons/prism/build.py -- /tmp/dch-prism
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/weapons/prism/range_scene.py -- /tmp/dch-prism/view full
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/weapons/prism/show.py -- /tmp/dch-prism /tmp/dch-prism/view full
```

## Helm 01 Mittel als Einzelprobe

Die neue Fassung liegt [getrennt vom bisherigen Export](../../art-source/export/spare/helmet01-study/). Die 25 vorhandenen Teile und der gemeinsame Bildersatz bleiben unverändert. Die Freigabe der Optik steht aus. Erst danach folgen Härtetest und weitere Teile.

| Ansicht | Farbe | Einheitlich grau |
| --- | --- | --- |
| Schräg | [Alt](bilder/spare-helm01-old-hero-paint.webp) · [Neu](bilder/spare-helm01-new-hero-paint.webp) | [Alt](bilder/spare-helm01-old-hero-gray.webp) · [Neu](bilder/spare-helm01-new-hero-gray.webp) |
| Vorn | [Alt](bilder/spare-helm01-old-face-paint.webp) · [Neu](bilder/spare-helm01-new-face-paint.webp) | [Alt](bilder/spare-helm01-old-face-gray.webp) · [Neu](bilder/spare-helm01-new-face-gray.webp) |
| Seite | [Alt](bilder/spare-helm01-old-side-paint.webp) · [Neu](bilder/spare-helm01-new-side-paint.webp) | [Alt](bilder/spare-helm01-old-side-gray.webp) · [Neu](bilder/spare-helm01-new-side-gray.webp) |
| Hinten | [Alt](bilder/spare-helm01-old-rear-paint.webp) · [Neu](bilder/spare-helm01-new-rear-paint.webp) | [Alt](bilder/spare-helm01-old-rear-gray.webp) · [Neu](bilder/spare-helm01-new-rear-gray.webp) |

Alle Bilder zeigen neu eingelesene FBX bei gleichem neutralem Licht in Cycles mit 40 Abtastungen je Bildpunkt. Grau behält die Normalen beider Modelle bei. Die schmale Stahlkante, der vorgezogene Kinnschutz und die rote 01 links am Hinterkopf sind Gestaltungsvorschläge. An der Seitenfuge und an den Schlitzen der Filter wirkt die Oberfläche in sehr großer Ansicht noch etwas weich. Stofffalten und die genähte Lederkante liegen innen am Hals und sind von außen kaum zu sehen.

| Umfang | Dreiecke | Byte vor dem Packen |
| --- | ---: | ---: |
| Bisheriger Helm | 2.450 | 240.108 |
| Neuer Helm als FBX | 12.916 | 516.140 |
| Normalen und Maske mit jeweils 512 × 512 Pixeln | — | 155.390 + 191.361 |
| Neuer Helm samt beiden Bildern | 12.916 | 862.891 |
| Neuer Helm samt Bildern und vier bisherige Teile | 29.348 | 2.106.331 |
| Dasselbe einschließlich der drei gemeinsamen Oberflächen | 29.348 | 7.529.936 |

Die [Messwerte](../../art-source/export/spare/helmet01-study/study.json) enthalten die 5.423.605 Byte gemeinsamer Bilder nur einmal. Zum früheren Ziel von 1,5 MB fehlen ohne diese gemeinsamen Bilder 606.331 Byte Einsparung. Von 30.000 Dreiecken bleiben 652 frei. Weitere eigene Bilder für die anderen vier Teile sind hier noch nicht eingerechnet. Die tatsächliche Größe in Unreal 5.9 ist offen.

### Aufbau und Nachbau

[Helmet01.blend](../../art-source/soldiers/helmet01/Helmet01.blend) enthält das ausgeblendete Arbeitsmodell `Workshop_High` mit 1.604.926 Dreiecken und die Spielfassung. Das Arbeitsmodell bleibt in der Quelle. Die beiden Fassungen benutzen übereinstimmende Flächenkoordinaten. [bake.py](../../art-source/soldiers/helmet01/bake.py) rechnet die feinen Normalen in die angenäherte lokale Basis der Spielfassung um, berechnet Krümmung aus den Änderungen der Normalen und prüft Verschattung mit 24 Strahlen je Messpunkt am feinen Modell. Schrauben und Filterstreben behalten ihre Form auch in der Spielfassung.

- UV0 `Bake` liest die beiden eigenen Bilder ohne sRGB. `T_H01_N` hat DirectX-Normalen. Bei `T_H01_ACW` enthält Rot die Umgebungsverschattung, Grün die Krümmung mit neutralem Wert 0,5, Blau Fugen und freiliegendes Metall und Alpha die Kennzeichnung. Alpha getrennt lesen.
- UV1 `Surface` wählt die Kachel in den vorhandenen drei 1K-Bildern `T_Spare_D`, `T_Spare_N` und `T_Spare_ORM`. [coating.py](../../art-source/soldiers/helmet01/coating.py) kombiniert zwei Größen derselben Oberflächen. Glas, lackierte Keramik und geöltes Leder haben unterschiedliche Deckschichten. Stahl, Gummi und grobes Gewebe nutzen ihre eigene Rauheit ohne Lack.
- Blender prüft die gespeicherten Bildkanäle, das zurückgelesene Skelett, die Halsnaht, Gewichte, Kopfgrenzen, UV-Lagen und die Dreieckszahl. Das Material `M_Spare_HelmStudy` liegt in Blender vor. Umsetzung und Prüfung in Unreal 5.9 stehen aus.

Aus der Projektwurzel mit Blender 5.2.1 neu bauen und prüfen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/helmet01/build.py -- /tmp/dch-helm01 24
```

Alle 16 Ansichten erzeugen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/helmet01/show.py -- /tmp/dch-helm01 /tmp/dch-helm01/view full
```

## Fertig zum Beurteilen: Läufer A1

Die neue Vorschau `kaefer-details.mp4` zeigt alle drei Käfer. Die älteren Käferbilder, `laeufer-bewegung.mp4` und `angriffe.mp4` zeigen den Stand vor der Überarbeitung.

| Datei in `art-source/export/beetle_runner/` | Inhalt |
| --- | --- |
| `SK_Beetle_Runner.fbx` | Modell mit Skelett, 51 Knochen, 26.436 Dreiecke |
| `SK_Beetle_Runner_LOD1.fbx`, `_LOD2`, `_LOD3` | Detailstufen mit 10.999, 4.500 und 1.358 Dreiecken |
| `AS_Beetle_Runner_*.fbx` | 13 Bewegungen mit 30 Bildern je Sekunde |
| `SM_Beetle_Runner_vane_*`, `*_leg_*` | 8 abgebrochene Teile, je 1.300 bis 1.748 Dreiecke, Nullpunkt am Gelenk |
| `T_Beetle_D`, `_N`, `_ORE` | Farbe, Struktur und Masken in 2K |
| `Beetle_Runner.json` | gemessene Dreiecke, Dateigrößen, Drehpunkte und Laufgeschwindigkeiten |

Maße in Ruhehaltung: 273 cm lang mit Krallen, 261 cm breit mit Beinen, 171 cm hoch. Blickrichtung +X, Nullpunkt am Boden.

### Bewegungen

`Idle`, `Walk` (107 cm/s), `Run` (492 cm/s), `ChargeWarn`, `ChargeRun` (656 cm/s), `AttackLunge` (Treffer bei Bild 12 bis 13), `HitFront`, `HitLeft`, `HitRight`, `Stagger`, `Death`. Alle laufen auf der Stelle. Die Geschwindigkeiten geben die Bewegung im Spiel vor. Dazu kommen `Blink` und `Snap` für gezielte Reaktionen.

### Geprüft

- Der Export wurde in Blender zurückgelesen: Maße in Zentimetern, Skalierung 1, Wurzelknochen `root`, keine losen Punkte, höchstens 2 Knochen je Punkt.
- Frühere Fassung mit 50 Läufern im Mittel 34 m entfernt, mit LOD2: Rückenspitzen und Bernstein bleiben erkennbar.
- Frühere Fassung mit abgebrochener Rückenplatte und abgebrochenem Vorderbein: Die Bruchstellen sind ocker bis grünlich.

### Nicht geprüft

- **Import in Unreal.** Auf dem Mac liegt nur 5.8, deshalb blieb Unreal zu. Achsen, Größe, Skelett und Bewegungen muss 5.9 bestätigen.
- Größe im fertigen Spiel. Gerechnet sind die drei Bilder rund 11 MB vor dem Packen, gemessen ist das nicht.
- Leistung mit 100 Gegnern.

### Was zur Vorlage noch fehlt

- Die Beinpanzer wirken glatter und röhrenförmiger als auf dem Bild, das Holzige und Zerklüftete fehlt teilweise.
- Das Moos besteht aus Polstern. Die hängenden Fäden fehlen.
- Der Kopf sieht stärker nach Vogelschnabel aus als in A1. Von der Seite verdecken die Hauer das offene Maul.
- Beim Sterben bleibt der Körper bauchwärts liegen, er kippt nicht ganz um.

## Zehn Waffenentwürfe zur Auswahl

[Die Galerie](waffen.html) zeigt jede Waffe schräg und seitlich. Die Einzelansichten füllen jeweils das Bild aus. Unter „Maßstab“ stehen alle zehn im gleichen Größenverhältnis. Die Nummern laufen zeilenweise von links nach rechts.

01 nimmt Spares Gewehr aus der Konzeptzeichnung auf. 05 greift das Relikt vom Titelbild auf. Die ersten acht Arten stammen aus [Waffen](../spieldetails/waffen.md). 09 und 10 sind Vorschläge. Die Namen bleiben vorläufig.

| Nr. | Arbeitsname | Art | Länge in cm | Dreiecke |
| --- | --- | --- | ---: | ---: |
| 01 | Linie | Sturmgewehr | 81,8 | 10.832 |
| 02 | Kurier | Maschinenpistole | 62,4 | 11.312 |
| 03 | Fernwacht | Scharfschützengewehr | 128,2 | 15.368 |
| 04 | Schleuse | Schrotflinte | 84,7 | 14.264 |
| 05 | Patience | Schweres Maschinengewehr | 99,7 | 19.384 |
| 06 | Wache | Dienstpistole | 24,6 | 7.916 |
| 07 | Vesper | Schwere Pistole | 36,5 | 8.424 |
| 08 | Stille | Betäubungspistole | 31,1 | 9.472 |
| 09 | Meridian | Polaritätsgewehr | 94,6 | 13.152 |
| 10 | Brennofen | Flammenwerfer | 86,3 | 16.060 |

In `art-source/weapons/arsenal.blend` liegen zehn Sammlungen mit je fünf Teilen. Gehäuse, Magazin oder Energiequelle, Verschluss oder bewegliche Abdeckung, Abzug und beidseitige Munitionsanzeige lassen sich einzeln bearbeiten. Der Wert `Fill` im jeweiligen Material `M_Ammo_W01` bis `M_Ammo_W10` steuert die Füllung von 0 bis 1. Die Vorschau zeigt 73 Prozent. Für die endgültige Beleuchtung in Blender F12 verwenden.

Die Datei wurde erneut in Blender 5.2.1 geöffnet. Geprüft sind alle 50 Teile, drei eingebettete Bilder mit je 1.024 × 1.024 Pixeln und die Ausrichtung der Anzeigen. Die Blender-Datei umfasst 7.833.321 Byte, die 21 WebP-Bilder zusammen 1.385.704 Byte. Die Studien haben noch keine Animationen, Detailstufen oder Unreal-Exporte. Die bisherigen beiden Spielwaffen bleiben separat erhalten.

Alle Entwürfe mit `arsenal.py` und `build_arsenal.py` neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/weapons/build_arsenal.py -- /tmp/dch10
```

Eine oder mehrere Nummern am Ende des Befehls erzeugen nur die jeweiligen Einzelbilder. Für die Galerie werden die PNGs mit `cwebp -q 92 -metadata none` in WebP umgewandelt. Aus `01-0.png` wird `bilder/waffen-01-0.webp`, aus `scale.png` wird `bilder/waffen-massstab.webp`. Bei Formänderungen die Maße im Protokoll und in der Galerie abgleichen.

## Sturmgewehr und Dienstpistole, dritte Fassung

Die Gehäuse sind nach der Rückmeldung neu gebaut. Dunkler Stahl, kleinere helle Schutzbleche, Schienen und ein gemeinsames Herstellerzeichen verbinden beide Waffen mit Spares Rüstung. Das Gewehr trägt ein kurzes Visier, ein gebogenes Magazin und eine offene Stütze. Die Pistole hat einen flacheren Schlitten. Der neue Mündungspunkt der Pistole steht in `Pistol.json`. Aktuelle Bilder sind `*-ansicht.webp` und `*-farbe.webp`. Die grauen Bilder zeigen den ersten Entwurf.

Die Modelle haben je vier Detailstufen, getrennte Teile für Magazin, Verschluss und Abzug sowie die Bewegungen `Fire` und `Reload` bei 30 Bildern/s. Nullpunkt am Griff, +X nach vorn. Die Hände gehören zur Spielfigur. Die Nachladebewegung bildet den Weg des Magazins und des Verschlusses ab. Handkontakt und Wechsel zum nächsten Magazin übernimmt das Spiel.

| Modell | Dreiecke von nah bis fern nach Rückimport | Export mit Bewegungen und JSON |
| --- | --- | --- |
| `art-source/export/rifle` | 24.800 / 12.896 / 5.930 / 2.290 | 2.107.889 Byte |
| `art-source/export/pistol` | 11.080 / 5.762 / 2.642 / 996 | 1.135.821 Byte |

Gemeinsamer Bildersatz `art-source/export/field` mit 1.024 × 1.024 Pixeln, 5.216.294 Byte. In Unreal `M_Field` mit D als Farbe, N als DirectX-Normalen und ORM ohne sRGB laden. Rot enthält Umgebungsschatten, Grün Rauheit, Blau Metallanteil. Die Blender-Dateien in `art-source/weapons` enthalten die drei Bilder mit dem für Blender passenden Grünkanal.

**Glutkammer.** Die Materialplätze `M_Ammo_Rifle` und `M_Ammo_Pistol` sind von der Waffe unabhängig. Auf beiden Seiten füllt sich UV0 entlang U von der Mündung zum Griff. Unterhalb von `Fill` leuchtet die Fläche. Bei 0 bleibt sie dunkel. Im Blender-Material lässt sich der Wert von 0 bis 1 einstellen. Das Spiel muss das Material und die Anbindung an die Munition in Unreal herstellen. Ein FBX enthält nur die Materialplätze. Die Vorschau zeigt eine rötliche Glut zur Unterscheidung vom Bernstein der Gegner.

Beide Blender-Dateien und alle zwölf FBX wurden zurückgelesen. Geprüft sind die eingebetteten Bilder, Skelett, Skalierung, Bewegungen und Füllrichtung in jeder Detailstufe. Der Unreal-Test steht aus.

## Spare mit wechselbarer Rüstung

Aktuell ist [wardrobe.blend](../../art-source/soldiers/wardrobe.blend) mit 13.741.858 Byte. Die Figur trägt zunächst die Startrüstung. Am ausgewählten Objekt `Armature` unter „Benutzerdefinierte Eigenschaften“ jeden der fünf Werte einzeln ändern. In der Materialvorschau sind auch die Farbtöne sichtbar.

| Wert | Auswahl | Bilder |
| --- | --- | --- |
| 0 | Grundkörper im Unteranzug | [Mit austauschbarem Kopf](bilder/spare-kit-00000.webp) |
| 1 | A01, mittel | [Startrüstung](bilder/spare-kit-11111.webp) |
| 2 | A05, mittel | [Ocker mit Schulterwalzen](bilder/spare-kit-22222.webp) |
| 3 | A03, schwer | [Leitplanke](bilder/spare-kit-33333.webp) |
| 4 | Nur für Helm, Brust und Handschuhe | [Alle drei mit Beinen und Stiefeln von 01](bilder/spare-kit-44411.webp) |

### Härtetest mit fünf Teilen

Die Wahl **4 / 4 / 4 / 3 / 3** am Objekt `Armature` zeigt die gewünschte Kombination. Helm und Brust stammen beide aus Erbstück, haben aber unterschiedliche Gewichte. Alle Teile verwenden die unveränderte Grundhaltung, Finger, Augenhöhe und Anschlüsse von Spare. [Die drei neuen Teile](../../art-source/soldiers/trial.py) folgen dem Bogen `varianten/vergleich-v2-2.webp`. Die Seiten und Rückseiten sind eigene Entwürfe. Der abgestufte Helm bleibt innerhalb der bisherigen Kopfmaße. Die Schärpe liegt gegenüber der Schaftstütze. Die Kupfermanschette ist innen kürzer, damit sie beim Zielen am Oberarm von 01 vorbeikommt.

[Gesamtansicht](bilder/spare-kit-44433.webp) · [Rücken](bilder/spare-kit-trial-rear.webp) · [Nahaufnahme](bilder/spare-kit-trial-close.webp) · [Rennen](bilder/spare-kit-trial-run.webp) · [Ausweichen](bilder/spare-kit-trial-dodge.webp) · [Zielen](bilder/spare-kit-trial-aim.webp) · [Hocke](bilder/spare-kit-trial-crouch.webp) · [Bauchlage](bilder/spare-kit-trial-resting.webp)

Mit den übrigen Teilen von 01 zeigen die Einzelbilder jeweils [07 schwerer Helm](bilder/spare-kit-41111.webp), [07 leichte Brust](bilder/spare-kit-14111.webp), [11 schwere Handschuhe](bilder/spare-kit-11411.webp).

Für die Auswahlliste je Platz gilt `slot_choices` aus [sizes.json](../../art-source/export/spare/modules/sizes.json). Die Ziffern sind lokale Blender-Werte. Im Spiel identifizieren `design`, `weight` und `slot` zusammen ein Rüstungsteil. Die alte Liste `choices` enthält nur die vollständigen Sets und den Unteranzug. `spread_deg.arms` und `spread_deg.legs` geben pro Seite den zusätzlichen Öffnungswinkel in Grad an. Für alle bisher geprüften Teile reichen 0 Grad. Der Prüfer meldet andere Werte, bis für diese auch angepasste Bewegungen getestet sind.

[Leitplanke](../../art-source/soldiers/road.py) folgt der schweren Fassung aus `concept-art-figuren/varianten/vergleich-v3-1.webp`. Die schräge Warnplatte endet fünf Zentimeter höher als im ersten 3D-Versuch, damit sie beim Hocken über den Oberschenkeln bleibt. Die inneren Kotflügelränder lassen Platz für den gedrehten Helm. Die äußeren Spitzen weichen nach hinten aus und die Leuchten sitzen weiter innen, damit die Handschuhe beim Laufen und Liegen vorbeikommen.

Die fünf Ziffern bezeichnen Helm, Brust, Handschuhe, Beine und Stiefel in dieser Reihenfolge. Die bisherigen Werte bleiben gültig. [31313](bilder/spare-kit-31313.webp) trägt Helm, Handschuhe und Stiefel von 03. Bei [13131](bilder/spare-kit-13131.webp) stammen Brust und Beine von 03. [11333](bilder/spare-kit-11333.webp) zeigt die schweren Beine und Stiefel mit Spares Oberkörper. Die zusätzlichen Ansichten [Hocke](bilder/spare-kit-crouch.webp) und [Bauchlage](bilder/spare-kit-resting.webp) zeigen jeweils 13113 in der statischen Prüfhaltung. Die Höhe der Bodenfläche folgt für diese Bilder dem tiefsten Punkt der Figur.

[Gemischt mit Brust 05](bilder/spare-kit-12121.webp) · [Gemischt mit Helm 05](bilder/spare-kit-21212.webp) · [Ohne Helm](bilder/spare-kit-02112.webp) · [Lebensanzeige](bilder/spare-kit-rear.webp)

Die gelbe Schachtwache ist 05 Mittel nach dem Bogen `varianten/vergleich-v3-1.webp`. A05 übernimmt die runden Schultern und breiten Beinschienen der vierten Figur aus `trupp-04.png` und die Farbe von Set 05 aus `sets-01.webp`. Der Kopf ist ein einfacher eigener Platzhalter ohne Gesichtsmimik. Der Unteranzug endet in dünnen Innenhandschuhen und weichen Innenschuhen. Für jede Stelle ist immer genau eine Variante sichtbar. Die beiden Schalter `Pouches` und `Holster` steuern zusätzliche Ausrüstung unabhängig davon mit 0 oder 1.

### Gurte, Taschen und Stoff

[Video in Echtzeit und Zeitlupe](spare-gurte.mp4) · [Rücken](bilder/spare-rear-00.webp) · [Ruhe](bilder/spare-side-00.webp) · [Ausschlag](bilder/spare-side-03.webp) · [Rückweg](bilder/spare-side-08.webp)

In der wechselbaren Figur trägt jede der vier Brustvarianten zwei freie Riemen am Rucksack. Die Stofflasche unter der Lebensanzeige biegt sich bis zum Saum. Der Taschenaufsatz besteht jetzt aus zwei Taschen hinten am Gürtel. Er ersetzt die starren Taschen rund um die Hüfte. Die neue Position von `Mount_Pouches` ist in Zentimetern (−17,5 / 0 / 105). In Blender `Pouches` auf 1 setzen und Bild 0 bis 45 abspielen. Die Anzeige und die harten Platten bleiben am Rücken. Beim festen Vergleichsmodell bleibt die frühere Ausrüstung starr.

Der [Bewegungsexport](../../art-source/export/spare/motion/AS_Spare_Sway.fbx) enthält einen einzelnen Antritt mit 46 Bildern bei 30 Bildern pro Sekunde, 602.348 Byte zusätzlich zu den Tabellen. Der Körper steht für die Beurteilung still. Die beiden Riemen schwingen unterschiedlich schnell nach. Die Taschen beruhigen sich früher, der Saum folgt der oberen Stoffhälfte. [sway.py](../../art-source/soldiers/sway.py) berechnet die Bewegung in 240 Schritten je Sekunde. Die Werte für Befestigung, Länge, Frequenz, Dämpfung und Winkel stehen unter `sway` in [sizes.json](../../art-source/export/spare/modules/sizes.json). Die Winkel beziehen sich auf die seitliche Achse der Grundhaltung. Bei positivem Ausschlag bewegt sich das freie Ende nach hinten.

Für Unreal 5.9 das gemeinsame Skelett samt allen Teilen zusammen aktualisieren. Die ursprünglichen 64 Knochen bleiben in ihrer Grundhaltung. `strap_l`, `strap_r` und `cloth_top` hängen an `spine_04`, `cloth_hem` an `cloth_top`, `pouch_l` und `pouch_r` an `pelvis`. Die sechs Knochen auch bei verdeckter Hauptfigur auswerten. Den Clip auf der Hauptfigur bei einem Antritt einmal lokal additiv über die Körperbewegung legen. Als Basis dient die Referenzhaltung. Die erste und letzte Pose sind neutral. Den Einfluss auf die sechs genannten Knochen begrenzen und beim Wiederholen keine Ausschläge addieren. Die Teile folgen der Hauptfigur. Auslösung im Spiel, Übergänge beim Laufen und eine laufende Simulation in Unreal sind offen.

### Übergabe an Unreal 5.9

Nur die 25 FBX in `art-source/export/spare/modules/` importieren. Jede enthält die nahe Fassung eines Teils. Die bisherigen 75 Dateien mit den Endungen `_LOD1` bis `_LOD3` sind entfallen. Beim Aktualisieren auch die frühere höchste Stufe ersetzen. Die drei weiteren Stufen in Unreal 5.9 erzeugen und im Wechsel prüfen. Die vier alten Stufen außerhalb dieses Ordners sind nur für das feste Vergleichsmodell bestimmt.

 [sizes.json](../../art-source/export/spare/modules/sizes.json) enthält je Teil den Platz, die verdeckten Körperbereiche in `hides`, den Dateinamen der Nahfassung, Dreiecke und Byte. `Helmet` ersetzt `Head`, `Chest` ersetzt `Torso` einschließlich Schultern und Oberarmen, `Gloves` ersetzt `Hands` samt Unterarmen, `Legs` ersetzt `Hips` samt Hüfte, Oberschenkeln und Knien, `Boots` ersetzt `Feet` samt Unterschenkeln. Die Teile folgen dem gleichen Skelett mit 70 Knochen. Für Leader Pose die Grundfigur als Quelle behalten und die verdeckten Abschnitte ausblenden. Bei ausgeblendeter Quelle müssen deren Knochen weiter aktualisiert werden.

Jedes der 25 Teile hat auch eine eigene JSON-Datei mit demselben Namen wie seine nahe FBX. Beispiel [A01-Brust](../../art-source/export/spare/modules/SK_Spare_A01_Chest.json). Das Feld `hides` nennt den zu ersetzenden Bereich. Ein leeres Feld lässt alle anderen Teile sichtbar. `materials` nennt die Materialplätze, `seams` die Anschlüsse. `design` und `weight` sind beim Unteranzug und bei Zubehör leer. Alle vier geschlossenen Helme ersetzen das ganze Teil `Head` einschließlich Gesicht.

Für einen späteren anderen Kopf die Kette `spine_05 → neck_01 → neck_02 → head` beibehalten. Die Gelenke liegen in der Grundhaltung auf der Mittelachse in 147, 158, 162 und 166 cm Höhe. Die Verbindung bei 165 cm folgt mit vollem Gewicht `neck_02`. Die Oberkante des harten Kragens liegt im Nacken niedriger, damit der Hinterkopf beim Anheben Platz hat. Bei einem MetaHuman-Kopf muss die Anschlusskontur angepasst und die Bewegung separat getestet werden. Der erste Versuch ist für Garrity vorgesehen.

Für die wechselbare Figur gelten die `ue_reference_sockets` aus **modules/sizes.json**. Der Schaft liegt auf einer erhöhten Stütze, damit er beim Zielen den Oberarm freilässt. Daher weicht `Shoulder_R` vom älteren Vergleichsmodell ab. Die Umrechnung steht weiter unten. `Mount_Tags`, `Mount_Badge`, `Mount_NightVision`, `Mount_Pouches` und `Mount_Holster` sind für Anbauteile vorgesehen. Die letzten beiden haben bereits eigene Modelle mit Knochengewichten. Diese folgen direkt dem Skelett und brauchen keine zweite Befestigung. Die drei anderen sind zunächst Ansatzpunkte.

### Gemeinsame Oberflächen

Alle Varianten verwenden dasselbe Material `M_Spare`. Nur die Lebensanzeige hat mit `M_Health` ein eigenes Material. Alle vier Brustteile enthalten sie an derselben Stelle. Die früheren Materialplätze `M_Ochre`, `M_Bronze` und `M_Skin` sind entfallen.

- Die drei gemeinsamen 1K-Bilder enthalten je 16 Kacheln mit 256 × 256 Pixeln. Keramik, Stahl, Gummi, rote Beschichtung, Ziermetall, Stoff und Leder gibt es jeweils in zwei Zuständen. Glas bleibt ohne Abrieb. Die bisher freie zweite Glaskachel trägt den Nietkopf. Das ist Kachel 13 ab null von links unten gezählt. Der Pixelvergleich zum alten Satz ergab bei allen drei Bildern ausschließlich dort Änderungen. Die stärker abgenutzten Kacheln liegen in der oberen Bildhälfte. Schmale Kanten, vordere Knieflächen, Ellenbogen und Sohlen bekommen mehr Abrieb. Die breiten Brustflächen bleiben ruhiger.
- Farbe und Verschleiß stehen in der Maske `FinishMask` direkt an den Flächenecken. Die Maske verwendet vier Byte je Ecke in Blender und ist in den FBX-Größen enthalten. Kein eigenes Bild je Set. Beim Import in Unreal die Vertexfarben aus der FBX übernehmen. Alte Modelle, alte Bilder und die neue Maske passen nicht zusammen.
- Für alle drei Texturen in Unreal bei der üblichen V-Achse nach unten `UV0 + VertexColor.A * float2(0, -0.5)` verwenden. In Blender gilt +0,5. Der Alphakanal wählt die abgenutzte Kachel, er steuert keine Transparenz. Bei RGB `000` bleibt die lineare Grundfarbe unverändert. Einzeln gesetzte Kanäle R, G und B wählen Ocker, Bronze oder Haut aus `tints_linear`. Für mehrere gesetzte Kanäle ausschließlich den jeweiligen Faktor aus `mixed_tints_linear` auf die Grundfarbe anwenden. `110` gibt Orange auf Keramik und Kupfer auf Metall, `101` Dunkelblau, `011` Schärpenblau und `111` die Glutschlitze. Nur bei `111` den Wert aus `emission_linear` zusätzlich als Leuchtfarbe verwenden. `M_Health` liest nur seinen eigenen Füllverlauf.
- [check_finish.py](../../art-source/lib/check_finish.py) prüft beim Rückimport die Kacheln und die Maske. Jede Fläche muss in einer Kachel bleiben und überall dieselben Schalterwerte haben. Glas bleibt frei von Abrieb. Die Gegenprobe mit einem absichtlich beschädigten Maskenwert schlug wie erwartet an. Bei A01 verwenden je nach Teil rund 6 bis 12 Prozent der Fläche außerhalb der festgelegten Kontaktzonen die abgenutzte Kachel. An den markierten Knie-, Ellenbogen- und Stiefelflächen ist sie durchgehend aktiv.

[fittings.py](../../art-source/soldiers/fittings.py) erzeugt Nieten, Schnallen, Gitter, Taschen und Lampen für alle Entwürfe. Der Nietkopf besteht aus einer flachen achteckigen Fläche auf der jeweiligen Platte. Vertiefung und Metallkante kommen aus dem gemeinsamen Bildersatz. Alle vier Maskenwerte sind dafür null. Die übrigen Anbauteile nutzen die Farbwahl der Rüstung. Taschen und Holster gibt es als getrennte, einmal gelieferte Teile. Feste Gitter und Leuchten zählen zur jeweiligen FBX.

Für ein einzelnes Teil im Inventar den Mittelpunkt seiner sichtbaren Geometrie als Drehpunkt nutzen. Die FBX selbst behalten den gemeinsamen Ursprung am Boden.

### Prüfung

[interfaces.json](../../art-source/soldiers/interfaces.json) gibt für alle Sets Lage, Achse, Umfang, Radien, Überdeckung und Knochen in Blender-Koordinaten vor. An beiden Enden jedes Einsatzes werden alle 20 Punkte, die verbindenden Kanten und das Gewicht von 100 Prozent am festgelegten Knochen in der gelieferten Stufe geprüft. Unter den Außenplatten laufen die Stoffeinsätze weiter. Die Naht am Ellenbogen verbindet Brust und Handschuh. Die Handgelenknaht liegt innerhalb des Handschuhteils.

[envelopes.json](../../art-source/soldiers/envelopes.json) legt die festen Höchstmaße nach dem [Vergleich der 36 Entwürfe](platz-ruestungen.md) fest. Alle Werte beziehen sich auf die Grundhaltung und auf den Knochen mit dem stärksten Einfluss. Die harte Helmkante beginnt bei 164 cm Höhe. Bis 174 cm reicht der Helm höchstens 18 cm pro Seite nach außen, darüber steigt die Grenze bis 26 cm bei 190 cm Höhe. Oben endet der Helm spätestens bei 210 cm. Die Schulter beginnt auf Kinnhöhe mindestens 20 cm neben der Mitte. In 190 cm Höhe sind es 31 cm. Die Schulter darf höchstens 62 cm zur Seite und 196 cm nach oben reichen. Die übrigen Grenzen bleiben bestehen.

- Beim Profiltest der Blender-Quelle und des Nah-Exports werden auch die Kanten zwischen den Eckpunkten geprüft. Die 16 vorhandenen Helm-Brust-Paare bestanden 240 zusätzliche Prüfungen bei Drehungen von −35° bis +35° in Fünferschritten.
- Die gespeicherte Blender-Datei schaltet alle 2.000 Kombinationen der fünf Plätze einschließlich Unteranzug. Darunter sind 576 Kombinationen ohne freie Stelle.
- Alle 25 FBX wurden zurückgelesen. Knochenhierarchie und vollständige Grundhaltung stimmen mit `SK_Spare.fbx` überein. Modell und Skelett haben Skalierung 1. Alle Teile verwenden zusammen zwei Materialnamen einschließlich der Lebensanzeige. Das Skript prüft die 211 möglichen Paare unterschiedlicher Plätze in sieben statischen Haltungen. Stehen, Rennen, Ausweichen, Zielen, Hocken, Liegen mit ausgestreckten Armen und Liegen mit aufgestützter Brust ergeben 1.477 Paarprüfungen. Beim Zielen kommt das Spielgewehr in höchster Detailstufe hinzu.
- Die geprüften Paare decken auch alle 32 Auswahlen aus 01 und 44433 in der gelieferten Stufe ab. Die Prüfung der gemischten Detailstufen im früheren Stand `e08a672` gilt nur für die damaligen Blender-Exporte.
- Die Bodenprüfung mit der vorhandenen Bewegung `Fit` umfasst 1.525 Messungen an den 25 Teilen. Die Grenze von 2 cm wurde eingehalten.
- Keine Lücke an den vorgeschriebenen Nahtpunkten und keine gemeldete Durchdringung außerhalb der Gelenkbereiche. Der Prüfbericht zählt auch die Überdeckungen innerhalb dieser Bereiche. Am Hals ist nur Überdeckung mit dem weichen Einsatz bis 8,5 cm Radius zulässig. Die alte feste Kragenkante von A01 löst bei der Gegenprobe einen Fehler aus. Für Taille, Ellenbogen und Knie gelten Prüfradien von 23, 12 und 16 cm um die jeweiligen Knochenanfänge. Eine absichtlich um 2 mm verschobene Naht und ein in die Brust versetzter Stiefel wurden erkannt.
- Die zusätzliche Prüfung [check_sway.py](../../art-source/soldiers/check_sway.py) liest die Bewegung zurück. Die 64 Körperknochen bleiben in Ruhe. 91 Zeitpunkte einschließlich halber Bilder in sieben Haltungen ergeben 637 Prüfsituationen. Geprüft werden alle vier Brustvarianten und die Taschen gegen die übrige Figur einschließlich Holster, gegen ihre eigenen festen Teile und gegeneinander. An der eigenen Befestigung muss Kontakt bestehen. Nur dort sind Überschneidungen innerhalb von 1,55 cm Radius um die Achse bei höchstens 5,2 cm Abstand zur Mitte entlang der Achse erlaubt. Die Nahfassung bestand. Eine absichtlich gelöste Tasche und eine in die Hüfte versetzte Tasche lösten die erwarteten Fehler aus.
- Die Prüfung deckt keine beliebigen Übergänge, keine von Unreal erzeugten Detailstufen und keine sonstigen Überschneidungen innerhalb eines Teils ab. Die vollständige Passform des starren Holsters und die gemischte Figur in Unreal 5.9 sind offen. Weitere Rüstungen folgen erst nach Freigabe durch die Projektleitung.

### Schulterkamera für 11 und 12

Vorschlag für Unreal 5.9, noch ohne Kameratest. Bei 11 die äußeren Aufsätze der Schulter auf der Kameraseite beim Anlegen der Waffe nach hinten absenken. Bei 12 die einzelnen Fächer des Helms zur Seite falten. Verdeckt danach noch ein Aufsatz den Bereich zwischen Kamera und Fadenkreuz, nur diesen Aufsatz für den eigenen Spieler kurz überblenden. Bei freier Sicht mit etwas Verzögerung zurückblenden, damit die Kante beim Atmen nicht flackert. Helm, Visier und Trefferflächen bleiben bestehen. Die Ansicht der Mitspieler ändert sich durch die lokale Ausblendung nicht.

Mit Brust 11 und Helm 12 zusammen beide Kameraseiten prüfen, auch an einer Wand, im Wechsel zwischen Stehen, Hocken und Liegen und beim Nachladen. Dabei müssen Zielpunkt und Lauf sichtbar bleiben. Die Schulter darf weder den Helm noch den Schaft schneiden.

### Speicherbedarf und Bildvergleich

Die 25 FBX umfassen zusammen **7.095.916 Byte**. Im Stand `e08a672` waren es 35.790.240 Byte für 100 Dateien. Das spart 28.694.324 Byte oder 80,2 Prozent. Allein der Wechsel auf die damalige Nahfassung ohne weitere Optimierung hätte 9.183.804 Byte ergeben. Der neue Export vereinfacht jedes Teil nach Platz, rundet Punkte auf 1/128 cm und Bildkoordinaten auf 1/4096. Die Nähte und die Anzeige kommen danach unverändert hinzu. Die feinere Geometrie bleibt in Blender.

| Auswahl | Vorher vier FBX je Teil in Byte | Jetzt eine je Teil in Byte | Dreiecke jetzt | Bildvergleich aus 3 m |
| --- | ---: | ---: | ---: | --- |
| 01 Mittel | 8.613.792 | 1.483.548 | 18.882 | [Quelle](bilder/spare-3m-11111-front-source.webp) · [Spielmodell](bilder/spare-3m-11111-front-near.webp) |
| 05 Mittel | 7.913.616 | 1.466.604 | 18.674 | [Quelle](bilder/spare-3m-22222-front-source.webp) · [Spielmodell](bilder/spare-3m-22222-front-near.webp) |
| 03 Schwer | 7.557.184 | 1.466.940 | 18.716 | [Quelle](bilder/spare-3m-33333-front-source.webp) · [Spielmodell](bilder/spare-3m-33333-front-near.webp) |
| Mischung 44433 | 7.681.088 | 1.430.044 | 17.318 | [Quelle](bilder/spare-3m-44433-front-source.webp) · [Spielmodell](bilder/spare-3m-44433-front-near.webp) |

[44433 von hinten vor der Umstellung](bilder/spare-3m-44433-back-source.webp) · [44433 von hinten nach Rückimport](bilder/spare-3m-44433-back-near.webp)

Die Vergleichsbilder zeigen mittige Ausschnitte aus 1920 × 1080 Pixeln mit 80 Grad horizontalem Sichtfeld und drei Metern Abstand zur Körpermitte. Das ist eine angenommene Kamera. Die Ausgangsbilder verwenden die Blender-Datei aus `e08a672`. Die rechte Fassung in der Gegenüberstellung zeigt die neu eingelesenen FBX. Kleine Unterschiede an den Fingern, den Kanten der Stiefel und den Glanzlichtern bleiben sichtbar.

[kit_budget.py](../../art-source/soldiers/kit_budget.py) prüft alle 576 vollständigen Kombinationen. Die Höchstwerte betragen 1.489.916 Byte und 18.894 Dreiecke, jeweils getrennt ermittelt. Es gibt bisher keine vollständige leichte Rüstung. Die Brust 07 Leicht hat 4.464 Dreiecke. Für einen vollständigen leichten Satz bleiben beim Richtwert von 15.000 damit 10.536 Dreiecke für die vier übrigen Plätze.

### Nahfassungen im Ausrüstungsfenster

Für den direkten Vergleich stammen die früheren FBX mit der Endung `_LOD1` aus `6f23a2a` und die neuen FBX ohne Endung aus `0798d33`. Beide sind aus den Exporten mit dem jeweils zugehörigen Bildersatz zurückgelesen. Beleuchtung, Drehpunkt und Kamera bleiben pro Motiv gleich. Die 3-m-Bilder zeigen die ganze Rüstung. Die 640 × 640 Pixel großen Einzelansichten stehen in vier Spalten und drei Zeilen mit jeweils 30° Drehung. Handschuh und Stiefel sind rechts einzeln gezeigt. Die Dateigrößen gelten für das Paar. Die Bilder sind Blender-Vorschauen für die große Einzelansicht. Eine Anbindung im Spiel steht noch aus.

| Rüstung | Frühere Nähe | Jetzt | Dreiecke vorher → jetzt | Vergleich aus 3 m |
| --- | ---: | ---: | ---: | --- |
| 01 Mittel | 2.151.580 Byte | 1.483.548 Byte | 29.090 → 18.882 | [Vorher](bilder/spare-3m-A01-old.webp) · [Jetzt](bilder/spare-3m-A01-near.webp) |
| 05 Mittel | 1.968.940 Byte | 1.466.604 Byte | 25.776 → 18.674 | [Vorher](bilder/spare-3m-A05-old.webp) · [Jetzt](bilder/spare-3m-A05-near.webp) |

Aus drei Metern bleiben die großen Formen gut erkennbar. In der Einzelansicht sind die Nieten auf der Stirnplatte von 01 teilweise entfallen, die verbleibenden Köpfe flacher und die Finger kantiger. Der Helm von 05 ist einzeln rund 15 kB größer. Die zusätzlichen Flächen dort halten die Rundung des Gehäuses. Die Brust und die Handschuhe bringen den größten Teil der Einsparung.

| Teil | 01 Landungstrupp | 05 Schachtwache |
| --- | --- | --- |
| Helm | [Vorher](bilder/spare-turn-A01_Helmet-old.webp) · [Jetzt](bilder/spare-turn-A01_Helmet-near.webp) | [Vorher](bilder/spare-turn-A05_Helmet-old.webp) · [Jetzt](bilder/spare-turn-A05_Helmet-near.webp) |
| Brust | [Vorher](bilder/spare-turn-A01_Chest-old.webp) · [Jetzt](bilder/spare-turn-A01_Chest-near.webp) | [Vorher](bilder/spare-turn-A05_Chest-old.webp) · [Jetzt](bilder/spare-turn-A05_Chest-near.webp) |
| Handschuh | [Vorher](bilder/spare-turn-A01_Gloves-old.webp) · [Jetzt](bilder/spare-turn-A01_Gloves-near.webp) | [Vorher](bilder/spare-turn-A05_Gloves-old.webp) · [Jetzt](bilder/spare-turn-A05_Gloves-near.webp) |
| Beine | [Vorher](bilder/spare-turn-A01_Legs-old.webp) · [Jetzt](bilder/spare-turn-A01_Legs-near.webp) | [Vorher](bilder/spare-turn-A05_Legs-old.webp) · [Jetzt](bilder/spare-turn-A05_Legs-near.webp) |
| Stiefel | [Vorher](bilder/spare-turn-A01_Boots-old.webp) · [Jetzt](bilder/spare-turn-A01_Boots-near.webp) | [Vorher](bilder/spare-turn-A05_Boots-old.webp) · [Jetzt](bilder/spare-turn-A05_Boots-near.webp) |

[compare_near.sh](../../art-source/soldiers/compare_near.sh) liest die frühere Fassung aus Git LFS und verwendet die aktuell ausgecheckten Spielmodelle für die Gegenseite. Die Bilder landen im Unterordner `images`.

```sh
nice -n 15 bash art-source/soldiers/compare_near.sh /tmp/dch-vergleich
```

### Hochrechnung für 180 Teile

Der Mittelwert je Platz beruht auf vier Helmen, vier Brustteilen, vier Handschuhpaaren, drei Beinteilen und drei Stiefelpaaren. Zusammen ergeben sie **1.462.255 Byte pro Rüstung** ohne gemeinsame Dateien. Für 36 Sätze wird mit den ungerundeten Werten gerechnet.

| Umfang | Byte roh |
| --- | ---: |
| 180 Rüstungsteile, hochgerechnet | 52.641.168 |
| Grundkörper mit fünf Teilen, Taschen und Holster, einmalig | 1.741.876 |
| Gemeinsame Bilder, einmalig | 5.423.605 |
| Gesamt für 36 Sätze mit Grundkörper, Zubehör und Bildern | 59.806.649 |

Vor der Umstellung ergab dieselbe Rechnung 299.034.039 Byte. Der Bewegungsclip mit 602.348 Byte und die aktuell 26 JSON-Dateien mit 30.529 Byte sind separat. Die FBX enthalten je Teil das vollständige Skelett. Die Größe des gepackten Spiels ist offen. Die vorgesehenen 35 MB schließen auch Waffen und Begleiter ein. Vor weiteren Rüstungen in Unreal 5.9 die Mischung 44433, die drei dort erzeugten Detailstufen und die Größe im Paket prüfen.

```sh
python3 art-source/soldiers/kit_budget.py
```

### Wechselbare Teile neu bauen

Aus dem Repo-Hauptordner ein frisches Zielverzeichnis verwenden. Die Prüfungen verwenden das feste Vergleichsmodell mit 70 Knochen und dessen Prüfbewegung aus dem Exportordner. Der Bau schreibt auch eine Kopie des gemeinsamen Bildersatzes in `atlas/`. Diese ist mit den drei vorhandenen Exportbildern bytegleich und wird im Repo nur einmal gespeichert.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/build_kit.py -- /tmp/dchkit
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/check_kit.py -- /tmp/dchkit/modules /tmp/dchkit/contacts.json /tmp/dchkit/wardrobe.blend
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/check_sway.py -- /tmp/dchkit/modules /tmp/dchkit/AS_Spare_Sway.fbx
```

Der Bildvergleich verwendet standardmäßig die neu gebaute Blender-Quelle. Für den historischen Vergleich als viertes Argument den Pfad zur früheren `wardrobe.blend` ergänzen.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/show_kit_lod.py -- /tmp/dchkit/wardrobe.blend /tmp/dchkit/modules /tmp/dchkit/vergleich
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/show_kit_fit.py -- /tmp/dchkit/wardrobe.blend /tmp/dchkit/poses
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/show_sway.py -- /tmp/dchkit/wardrobe.blend /tmp/dchkit/frames
```

```sh
nice -n 15 ffmpeg -loglevel error -y -framerate 30 -i /tmp/dchkit/frames/side-%02d.png -filter_complex "[0:v]split=2[a][b];[a]tpad=start_mode=clone:start_duration=0.35,setpts=PTS-STARTPTS[fast];[b]setpts=3*(PTS-STARTPTS),fps=30,tpad=start_mode=clone:start_duration=0.35[slow];[fast][slow]concat=n=2:v=1:a=0,format=yuv420p[out]" -map '[out]' -threads 4 -movflags +faststart -vcodec libx264 -crf 16 /tmp/dchkit/spare-gurte.mp4
```

## Spare, zweite Fassung als festes Vergleichsmodell

[Vergleichsbild mit Gewehr](bilder/spare-pose.webp) · [Nahansicht](bilder/spare-detail.webp) · [Vier Ansichten](bilder/spare-grid.webp) · [Rücken](bilder/spare-2.webp) · [Vorlage](../concept-art-figuren/3d/spare/vorlage.webp)

Die erste Figur links in `trupp-06.png` dient als Vorlage. Die Haltung und die Kamera sind nach Augenmaß angenähert. Der Helm sitzt tiefer im Kragen. Der Oberkörper hat einen breiteren Brustschutz, drei überlappende Bauchplatten und Ledergurte. Die Ärmel und Hosenbeine haben Falten, die Handschuhe einzelne Knöchelpolster. Die Oberschenkel sind vorn, seitlich und hinten gepanzert. Einige Kanten haben eingedrückte Stellen. Der Stoff liegt an den Ellenbogen noch regelmäßiger als in der Zeichnung. Die früheren goldenen Schienen entfallen. Die Schienbeinplatten laufen in einem gefalteten Keramikgrat zum Knöchel aus. Die Rückenanzeige behält ihre Lage und ihren Füllverlauf. Ein glatter Metallring ersetzt die Zähne.

`art-source/soldiers/spare.blend` umfasst 9.846.105 Byte. Die Figur ist mit Helm rund 192 cm hoch, schaut nach +X und steht am Ursprung. Der Export in `art-source/export/spare` enthält vier Detailstufen mit 76.622 / 28.354 / 11.088 / 4.012 Dreiecken. 13.674.637 Byte mit Prüfbewegung, JSON und den drei eigenen Bildern. Das ist die Größe der Quelldateien vor dem Packen für Unreal.

- Die wechselbaren Teile stehen oben. Das feste Vergleichsmodell wird für den Bildvergleich und die bisherigen Bewegungsprüfungen aufbewahrt.
- **Materialwechsel.** Spare hat jetzt das eigene Material `M_Spare` mit drei 1K-Bildern im Exportordner, zusammen 5.357.383 Byte. `T_Spare_D` ist die Farbe mit sRGB, `T_Spare_N` die Struktur mit dem Grünkanal für Unreal und `T_Spare_ORM` enthält Schatten, Rauheit und Metallanteil ohne sRGB. Die Waffen behalten `M_Field` und ihre bisherigen 1K-Bilder. Für die Texturen von Spare verwendet `finish.py` drei CC0-Fotos. Quellen und Bearbeitung stehen in [KI und Assets](ki-und-assets.md).
- 70 Knochen, A-Pose, Wurzel `root`, `pelvis`, fünf Rücken- und zwei Halsknochen, Finger und Drehknochen. Eigene Proportionen. Zum Übertragen von Bewegungen in Unreal die Ketten für Rumpf, Kopf, Arme, Beine und Finger zuordnen und die Grundpose abgleichen. Der Aufbau folgt den Namen der Unreal-Mannequins. Er hat keine zusätzlichen IK- oder Korrekturknochen. Die Drehknochen sind für die Zuordnung vorhanden, die Panzerteile bewegen sich starr mit ihrem jeweiligen Gelenk.
- Die Lebensanzeige `M_Health` ist am Rucksack befestigt und separat austauschbar. UV0.U steigt von unten nach oben von 0 bis 1. Der gleiche Füllvergleich wie bei der Waffe funktioniert. Die Vorschau ist türkis, der ausgeschaltete Einsatz bleibt dunkel. Die endgültige Farbe und die Zeichen aus dem Interface legt das Spiel fest.
- Die fünf FBX des festen Modells wurden zurückgelesen. Die ursprünglichen 64 Knochen, ihre Hierarchie und Grundstellung, die Namen der 28 Objekte in vier Stufen sowie Form und Bildkoordinaten der Lebensanzeige stimmen mit der ersten Fassung überein. `AS_Spare_Fit` ist weiterhin eine Prüfbewegung für die Gelenke. Keine neue Laufbewegung.
- Die Haltung mit Gewehr dient ausschließlich dem Vergleich. `portrait.py` lädt Entwurf 01 aus `art-source/weapons/arsenal.blend` nach dem Export. Die Prüfung vergleicht die Dreiecke aller sieben Teile der Figur mit den fünf Teilen des Gewehrs. In dieser einzelnen Haltung wurden keine Überschneidungen zwischen Figur und Waffe gefunden. Beim Schießen, Nachladen und Laufen muss der Griff in Unreal 5.9 separat abgestimmt werden. Auch die Übertragung von Bewegungen und die Anzeige im Spiel sind noch offen.

### Gewehr anlegen

Die sechs Ansatzpunkte gehören zum Spielgewehr der dritten Fassung (`SK_Rifle`). Der Bildvergleich oben zeigt weiterhin Entwurf 01. Für das Spielgewehr liegt die linke Hand 1,5 cm tiefer, damit der Handschuh Platz unter den Rippen hat.

| Spare | Gewehr | Verwendung in Control Rig |
| --- | --- | --- |
| `Weapon_R` an `hand_r` | `Grip_R` am Ursprung | Nur hier das Gewehr fest anbringen. |
| `Palm_L` an `hand_l` | `Foregrip_L` | Die Handfläche am Vordergriff ausrichten. Beim Nachladen den Einfluss lösen. |
| `Shoulder_R` an `clavicle_r` | `Stock` | Beim Anlegen den rechten Arm so führen, dass der Schaft die Schulterplatte trifft. Die Schulter bleibt ein Ziel ohne zweite Befestigung. |

In `spare.blend` und `rifle.blend` sind die Punkte als Pfeile an den Knochen befestigt. In Blender die Einblendungen aktivieren. Unreal muss die Punkte aus `ue_reference_sockets` in [Spare.json](../../art-source/export/spare/Spare.json) und [Rifle.json](../../art-source/export/rifle/Rifle.json) übernehmen. Die Dateien ergänzen den Import, sie erzeugen keine automatischen Sockets.

1. Beim Import Zentimeter, +X nach vorn, +Y nach rechts und +Z nach oben prüfen. Die JSON-Werte liegen schon in diesen Achsen vor. `position_cm` und `rotation_xyzw` beschreiben den Punkt im Raum des ganzen Modells in der Grundhaltung. Skalierung 1.
2. In Unreal die Grundhaltung des jeweiligen Knochens im selben Modellraum lesen. Mit `SocketRef.GetRelativeTransform(BoneRef)` in den lokalen Versatz umrechnen. Diesen Versatz am angegebenen Knochen als Socket oder als Hilfspunkt im Control Rig anlegen. So bleibt die tatsächliche Ausrichtung der importierten Knochen erhalten.
3. Für die linke Hand in Unreal den Vordergriff in Spares Modellraum bringen. Mit `PalmLocal.Inverse() * ForegripInSpare` das Ziel des Handgelenks bilden. Sonst landet das Handgelenk selbst am Griff. Beim Anlegen zuerst die rechte Hand führen, dann das linke Ziel aus der endgültigen Gewehrlage bestimmen. Die Schulterausrichtung dient als Beispiel für einen seitlich gedrehten Oberkörper.

Die Blender-Prüfung liest beide Dateien und die JSON-Werte neu ein. Alle sechs Punkte folgten ihren Knochen über 31 Bilder von `Fit`, 4 von `Fire` und 46 von `Reload` am jeweiligen Modell. In einer einzelnen Anlegehaltung erreichen beide Arme ihre Ziele. Vom Schultergelenk zum Handgelenk sind es rechts 36,99 cm und links 46,05 cm bei jeweils 47,72 cm Armlänge. In dieser Haltung schneiden die geprüften Handschuh- und Schulterplattendreiecke das Gewehr nicht. Die Finger verwenden für den Test die vorhandene Vergleichshaltung. Die endgültige Handhaltung, die Bewegungen beim Nachladen und der Test in Unreal 5.9 stehen aus.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/lib/check_mounts.py -- art-source/export art-source/soldiers/spare.blend art-source/weapons/rifle.blend
```

### Spare neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/soldiers/build_spare.py -- /tmp/dch2/export /tmp/dch2/src /tmp/dch2
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_field.py -- /tmp/dch2/export/spare /tmp/dch2/src/spare.blend
```


## Spucker A4, The Porter und gemeinsamer Bildersatz

Jedes Tier hat sechs einzeln abtrennbare Beine, zwei abtrennbare Panzerhälften und die gleiche Hierarchie aus 51 Knochen. Für jedes Tier dessen eigene Skalierung und Bewegungen verwenden. Alle 73 FBX wurden in Blender zurückgelesen. Angaben zu den Größen beziehen sich auf die Quellen für den Import, einschließlich JSON. Die Größe des gepackten Spiels ist noch offen.

| Ordner unter `art-source/export` | Dreiecke nah bis fern nach Rückimport | Bewegungen | Größe |
| --- | --- | --- | --- |
| `beetle_runner` mit gemeinsamem Bildersatz | 26.436 / 10.999 / 4.500 / 1.358 | 13 | 21.035.908 Byte |
| `beetle_spitter` | 26.816 / 11.000 / 4.499 / 1.371 | 11 | 7.230.101 Byte |
| `beetle_porter` | 40.300 / 10.999 / 4.500 / 1.331 | 13 | 8.497.092 Byte |

- **Läufer.** Breitere Schulteransätze und nach außen geführte Knie trennen die drei Beinpaare. Das Maul ist in Ruhe geschlossen. Die Zangen öffnen sich vor dem Biss und ziehen beim Zuschnappen an.
- **Spucker.** Rund 2,95 m lang und 1,60 m hoch. Bei `Spit` schwillt der bernsteinfarbene Kehlsack an. Bild 26 bei 30 Bildern/s löst den Schuss aus. `lip_cm_rest` im JSON mit dem Kopf bewegen. Zielmarkierung und Geschoss erzeugt das Spiel.
- **The Porter.** Rund 5,60 m lang und 2,92 m hoch. Das eingewachsene Tor sitzt an der Brust. Auf `ChargeWarn` folgt `ChargeRun`. Bei einem Treffer auf eine Säule zu `RamStuck` wechseln. Die Schwachstelle sitzt hinten. Das Spiel steuert Bewegung im Raum, Kollision und Schaden.

### Bewegliche Details und Auslöser

Die drei Tiere nutzen ein eigenes Skelett. Zu den 31 bisherigen Knochen kommen zwei Schutzlider und je drei Zehen pro Fuß. Die Zehen tragen ihre eigenen Krallen. Beim Abheben rollen sie versetzt ein, vor dem Aufsetzen spreizen sie sich wieder. Bei Verlust eines Beins immer den ganzen Zweig ab dem Oberschenkel ausblenden, einschließlich der drei Zehen.

- **Im Stand.** Die Schleife dauert 4,8 Sekunden. Brust, Rückenplatten, Kopf, Zangen und Fühler bewegen sich zeitversetzt. Die Tiere setzen einzelne Füße um und blinzeln. Beim Spucker öffnen sich zwei weiche Klappen im Trichter. Der Porter bewegt die Zangen unabhängig vom Tor.
- **Spielanbindung in Unreal 5.9.** Modelle, Bewegungen und Bilder gemeinsam aktualisieren. Die alten 31-Knochen-Exporte passen nicht mehr. Die Startzeit der Schleife pro Tier variieren, damit die Gruppe nicht gleichzeitig blinzelt. Bei größerer Entfernung die zusätzlichen Reaktionen auslassen. Die Laufbewegungen enthalten bereits das Abrollen der Krallen.
- **Gezielte Reaktionen.** Für `Blink` und `Snap` jeweils in Unreal eine lokale additive Animation anlegen. Als Basis Bild 0 derselben Sequenz wählen. Die Clips beginnen und enden neutral. Die Knochenliste steht pro Tier im JSON unter `additive_local_frame_zero`. Über einen Slot und `Layered Blend per Bone` die Wirkung auf diese Knochen begrenzen. `Blink` schließt nur die Schutzlider. `Snap` bewegt Unterkiefer und Zangen, beim Spucker nur die Trichterklappen. Vorschlag für die Auslösung beim ersten Erkennen eines Spielers oder als Reaktion auf ein Geräusch. Während Biss, Schuss, Treffer und Tod keine zusätzlichen Reaktionen darüberlegen. Die passenden Reaktionen sind dort bereits eingebaut.
- **Zeitpunkte.** Treffer beim Sprung in Bild 12 bis 13, Spuckgeschoss in Bild 26. Die Ereignisse in Unreal mit Animation Notifies setzen. Die FBX liefern die Bewegungen. Spielcode, Ereignisse und die Zuordnung in Unreal stehen aus.

### Prüfung der Bewegungen

In der alten Fassung schnitten sich Vorder- und Mittelbeine beim Laufen, beim Porter bereits im Stand. Beim Läufer gerieten Krallen während des Sterbens bis 30 cm unter den Boden. Zu den Ursachen gehörten zu dicht sitzende Beine, der Drehpunkt am Fußgelenk und einzelne zu lange Schritte. Der neue Ablauf löst die Stellung der Knie nach dem Abrollen anhand der tiefsten Oberflächenpunkte erneut. Jede Bewegung schreibt auch unveränderte Positionen und Größen, damit beim Wechsel keine Werte aus dem vorherigen Clip stehen bleiben.

`check_contacts.py` prüft für jede der 37 Bewegungen alle vier Detailstufen bei 30 Bildern pro Sekunde und jeweils auf halber Strecke dazwischen. In 9.692 Stichproben schnitten sich weder verschiedene Beine noch die geprüften Kopfteile und Beine. Kein Messpunkt lag unter der Bodenebene. Geprüft werden die tatsächlichen Dreiecke, nicht nur Gelenkabstände. Überlappungen innerhalb eines Beins, die Anschlüsse am Rumpf, Mischungen verschiedener Bewegungen, Schrägen und Gelände sind von dieser Prüfung ausgenommen. Die separate Prüfung in `check_family.py` stellt sicher, dass sich an der Mittelnaht des Trichters keine Fläche über beide Klappen spannt. Der Test ersetzt keine Leistungsprüfung im Spiel.

Beim Export einzelner Bewegungen ohne Modell dient eine neutrale Stellung bei Bild −1 als Vorgabe. Sie liegt außerhalb des exportierten Bereichs und verändert die Länge der Bewegung nicht. Ohne diese Vorgabe konnte der Rückimport eine beliebige Stellung als Grundhaltung deuten. `check_actions.py` hat die Bewegungen aller 51 Knochen in 1.230 Einzelbildern nach dem Rückimport mit der Quelle verglichen. Die größte Abweichung der Verschiebung lag unter 0,001 cm.

Als technische Grundlagen dienten die [Blender-Dokumentation zum Dreiecksvergleich](https://docs.blender.org/api/current/mathutils.bvhtree.html), Epics Anleitungen zu [überlagerten Bewegungen](https://dev.epicgames.com/documentation/unreal-engine/using-layered-animations-in-unreal-engine?application_version=5.9), [Slots](https://dev.epicgames.com/documentation/unreal-engine/animation-slots-in-unreal-engine?application_version=5.9) und [zeitgebundenen Ereignissen](https://dev.epicgames.com/documentation/unreal-engine/animation-notifies-in-unreal-engine).

### Bodenprüfung der exportierten Figuren

`art-source/lib/check_ground.py` liest die exportierten Körper und Bewegungen wieder ein. Es spielt jede Bewegung bei 30 Bildern pro Sekunde auf allen vier Detailstufen ab und prüft zusätzlich die Mitte zwischen zwei Bildern. Gemessen wird der tiefste Punkt aller bewegten Teile in Zentimetern, einschließlich Krallen und Schuhsohlen. Bei mehr als 2 cm unter der Ebene Z = 0 meldet die Prüfung Figur, Detailstufe, Bewegung, Bild ab null, Teil und Tiefe. Blender beendet den Prüflauf mit `--python-exit-code 1` dann als Fehler. Die Dateien stehen zu diesem Zeitpunkt bereits im Ausgabeordner.

Die Prüfung läuft am Ende von `build_runner.py` und `build_spare.py` sowie in `check_fbx.py`, `check_actions.py` und `check_field.py`. Pro Figur gehört ein vollständiger Satz von Modellen, Bewegungen und der zugehörigen JSON-Datei in einen eigenen Ordner. Lose Bruchstücke und Waffen haben ihren Ursprung am Anschluss oder Griff. Sie werden nicht gegen die Bodenebene geprüft. Spares Ausrüstung wird an der vollständigen Figur mitgemessen.

| Figur | Bewegungen | Messungen über alle Detailstufen |
| --- | ---: | ---: |
| Läufer | 13 | 3.204 |
| Spucker | 11 | 3.060 |
| The Porter | 13 | 3.428 |
| Spare | 1 | 244 |

Alle 9.936 Messungen lagen innerhalb der Grenze. Die niedrigste Stelle des Läufers blieb bei `Run` 0,354 cm, bei `ChargeRun` 0,392 cm und bei `Death` 0,418 cm über dem Boden. Als Gegenprobe löste der alte Export mit 31 Knochen bei allen drei Bewegungen einen Fehler aus. Die Messung gilt für die einzelnen Bewegungen auf ebenem Boden. Übergänge, Gelände und das Verhalten in Unreal bleiben gesondert zu prüfen.

Die Bodenprüfung lässt sich auch unabhängig vom Neubau auf den vorhandenen Exporten ausführen.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/lib/check_ground.py -- art-source/export/beetle_runner art-source/export/beetle_spitter art-source/export/beetle_porter art-source/export/spare
```

## Als Nächstes

1. In Unreal 5.9 die Kombination 44433 mit 01 Mittel mischen, auf die endgültigen Bewegungen übertragen und die Paketgröße messen. Bis zur Freigabe durch die Projektleitung keine weiteren Rüstungen bauen. Danach die übrigen mittleren Varianten, dann Schwer und Leicht. 05 Schwer behält menschliche Füße in Stiefeln.
2. In Unreal 5.9 die Übergänge der Bewegungen, den Bodenkontakt auf Schrägen und die Kosten bei 100 Gegnern prüfen.
3. Waffen und Anzeigen in Unreal 5.9 testen.
4. Für den Hirten und den Schützen die bestätigten Entwürfe prüfen. Die drei freigegebenen Bildanfragen für Spare, A4 und The Porter sind verbraucht. Keine neuen Anfragen für die Waffen.

## Neu bauen

Aus dem Hauptordner des Repos. Nacheinander starten, `nice` lässt dem Rechner Luft.

Für alle drei Tiere zuerst die beiden Zielordner vorbereiten und dann den gemeinsamen Export starten.

```sh
mkdir -p /tmp/dch2/src /tmp/dch2/export
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/build_runner.py -- /tmp/dch2/export/beetle_runner /tmp/dch2/src/beetle_runner.blend --family
```

Modell- und Bewegungsprüfung mit allen drei Tieren

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/check_family.py -- /tmp/dch2/src
```

Kontaktprüfung mit vier Detailstufen und zwei Messungen je Bildabstand

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/check_contacts.py -- /tmp/dch2/src 4 2
```

Vergleich der Gelenkbewegungen vor und nach dem FBX-Export

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/check_actions.py -- /tmp/dch2/src /tmp/dch2/export
```

Rückimport pro Ordner, jeweils mit dem Ergebnis `PROBLEMS 0`

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/beetle_runner
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/beetle_spitter
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/beetle_porter
```

Nahaufnahmen der Bewegungen

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/show_detail.py -- /tmp/dch2/src /tmp/dch2/clip
```

Vorschau und kurze Angriffsfolge

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/show_family.py -- /tmp/dch2/src /tmp/dch2/family
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/show_attacks.py -- /tmp/dch2/src /tmp/dch2/attacks
```

Ansichten. Statt `stills` gehen auch `broken`, `swarm` und `video`:

```sh
nice -n 15 blender -b --factory-startup -P art-source/beetles/show_runner.py -- /tmp/dch2/src/beetle_runner.blend /tmp/dch_build/show stills
```

Waffen, gemeinsame Oberflächen, Bewegungen, Exporte und Vorschau

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/weapons/build_weapons.py -- /tmp/dch2/export /tmp/dch2/src /tmp/dch2
```

Prüfung für Gewehr, für Pistole beide Vorkommen von `rifle` durch `pistol` ersetzen

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_field.py -- /tmp/dch2/export/rifle /tmp/dch2/src/rifle.blend
```

Graue Grundform

```sh
nice -n 15 blender -b --factory-startup -P art-source/weapons/preview_shape.py -- /tmp/dch_build/weapons grey
```

## Aufbau der Skripte

| Skript | Aufgabe |
| --- | --- |
| `lib/meshkit.py` | Platten, Röhren, Moos, Anordnung der Bilder |
| `lib/texkit.py` | berechnete Oberflächen je Material |
| `lib/blkit.py`, `lib/rigkit.py` | Blender-Objekte, Vorschau, Skelett, Bewegungen |
| `lib/hardkit.py` | kantige Bauteile für Waffen |
| `beetles/runner.py` | Form und Gelenke des Läufers |
| `beetles/motion.py` | Bewegungen, gelten für die ganze Käferfamilie |
| `beetles/family.py` | gemeinsamer Bildersatz und Material |

## Worauf man achten muss

- **Gemeinsame Bilder.** Alle drei Tiere benutzen die drei Dateien unter `beetle_runner`. Der 2K-Bildersatz umfasst 148 Flächen und ist zu 79 Prozent belegt. Bei jeder Änderung der Anordnung alle Modelle und Bruchstücke gemeinsam exportieren. Die frühere Einzelanordnung passt dazu nicht mehr.
- **Struktur-Bild:** `T_Beetle_N.png` hat den Grünkanal für Unreal umgedreht. Die Blender-Datei enthält die passende Fassung für Blender.
- **ORE-Bild:** Rot ist Schatten in Fugen, Grün ist Rauheit, Blau ist Leuchten. In Unreal ohne sRGB laden.
- **Abbrechen:** Beim Körper den Knochen `vane_l` oder zum Beispiel `front_femur_l` ausblenden und das passende `SM_`-Teil am selben Gelenk erzeugen. Die Bruchfläche am Körper liegt schon darunter.
- **Alle sechs Beine teilen sich dieselben Flächen.** Eine Änderung in `legs()` wirkt überall.
- **Farbe der Bruchstellen nie rot**, siehe `paint_core` in `texkit.py`.
- **Blender-Dateien nur über das jeweilige Bauskript speichern**, nach `/tmp`, dann kopieren. Normales Speichern in Blender schreibt den privaten Benutzerordner in die Datei. Vor dem Push mit `zstd -dc DATEI | strings` prüfen. Vorschaubilder ohne Metadaten ablegen.
- **Git LFS:** Der Push-Hook ist nicht eingerichtet. Vor `git push` erst `git lfs push origin jam/modelle` ausführen.
