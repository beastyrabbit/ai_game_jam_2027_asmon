# 3D-Modelle: Stand und Übergabe

Stand 1. Januar 2027. Ob ein Modell gut aussieht, entscheidet der User. Für Spare sind der Grundkörper und drei mischbare Rüstungen bereit.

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

Aktuell ist [wardrobe.blend](../../art-source/soldiers/wardrobe.blend) mit 12.976.335 Byte. Die Figur trägt zunächst die Startrüstung. Am ausgewählten Objekt `Armature` unter „Benutzerdefinierte Eigenschaften“ jeden der fünf Werte einzeln ändern. In der Materialvorschau sind auch die Farbtöne sichtbar.

| Wert | Auswahl | Bilder |
| --- | --- | --- |
| 0 | Grundkörper im Unteranzug | [Mit austauschbarem Kopf](bilder/spare-kit-00000.webp) |
| 1 | A01, mittel | [Startrüstung](bilder/spare-kit-11111.webp) |
| 2 | A05, schwer | [Ocker mit Schulterwalzen](bilder/spare-kit-22222.webp) |
| 3 | A03, schwer | [Leitplanke](bilder/spare-kit-33333.webp) |

[Leitplanke](../../art-source/soldiers/road.py) folgt der schweren Fassung aus `concept-art-figuren/varianten/vergleich-v3-1.webp`. Die schräge Warnplatte endet fünf Zentimeter höher als im ersten 3D-Versuch, damit sie beim Hocken über den Oberschenkeln bleibt. Die inneren Kotflügelränder lassen Platz für den gedrehten Helm. Die äußeren Spitzen weichen nach hinten aus und die Leuchten sitzen weiter innen, damit die Handschuhe beim Laufen und Liegen vorbeikommen.

Die fünf Ziffern bezeichnen Helm, Brust, Handschuhe, Beine und Stiefel in dieser Reihenfolge. Die bisherigen Werte bleiben gültig. [31313](bilder/spare-kit-31313.webp) trägt Helm, Handschuhe und Stiefel von 03. Bei [13131](bilder/spare-kit-13131.webp) stammen Brust und Beine von 03. [11333](bilder/spare-kit-11333.webp) zeigt die schweren Beine und Stiefel mit Spares Oberkörper. Die zusätzlichen Ansichten [Hocke](bilder/spare-kit-crouch.webp) und [Bauchlage](bilder/spare-kit-resting.webp) zeigen jeweils 13113 in der statischen Prüfhaltung. Die Höhe der Bodenfläche folgt für diese Bilder dem tiefsten Punkt der Figur.

[Gemischt mit schwerer Brust](bilder/spare-kit-12121.webp) · [Gemischt mit schwerem Helm](bilder/spare-kit-21212.webp) · [Ohne Helm](bilder/spare-kit-02112.webp) · [Lebensanzeige](bilder/spare-kit-rear.webp)

A05 übernimmt die runden Schultern und breiten Beinschienen der vierten Figur aus `trupp-04.png` und die Farbe von Set 05 aus `sets-01.webp`. Der Kopf ist ein einfacher eigener Platzhalter ohne Gesichtsmimik. Der Unteranzug endet in dünnen Innenhandschuhen und weichen Innenschuhen. Für jede Stelle ist immer genau eine Variante sichtbar. Die beiden Schalter `Pouches` und `Holster` steuern zusätzliche Ausrüstung unabhängig davon mit 0 oder 1.

### Gurte, Taschen und Stoff

[Video in Echtzeit und Zeitlupe](spare-gurte.mp4) · [Rücken](bilder/spare-rear-00.webp) · [Ruhe](bilder/spare-side-00.webp) · [Ausschlag](bilder/spare-side-03.webp) · [Rückweg](bilder/spare-side-08.webp)

In der wechselbaren Figur trägt jede der drei Brustvarianten zwei freie Riemen am Rucksack. Die Stofflasche unter der Lebensanzeige biegt sich bis zum Saum. Der Taschenaufsatz besteht jetzt aus zwei Taschen hinten am Gürtel. Er ersetzt die starren Taschen rund um die Hüfte. Die neue Position von `Mount_Pouches` ist in Zentimetern (−17,5 / 0 / 105). In Blender `Pouches` auf 1 setzen und Bild 0 bis 45 abspielen. Die Anzeige und die harten Platten bleiben am Rücken. Beim festen Vergleichsmodell bleibt die frühere Ausrüstung starr.

Der [Bewegungsexport](../../art-source/export/spare/motion/AS_Spare_Sway.fbx) enthält einen einzelnen Antritt mit 46 Bildern bei 30 Bildern pro Sekunde, 602.348 Byte zusätzlich zu den Tabellen. Der Körper steht für die Beurteilung still. Die beiden Riemen schwingen unterschiedlich schnell nach. Die Taschen beruhigen sich früher, der Saum folgt der oberen Stoffhälfte. [sway.py](../../art-source/soldiers/sway.py) berechnet die Bewegung in 240 Schritten je Sekunde. Die Werte für Befestigung, Länge, Frequenz, Dämpfung und Winkel stehen unter `sway` in [sizes.json](../../art-source/export/spare/modules/sizes.json). Die Winkel beziehen sich auf die seitliche Achse der Grundhaltung. Bei positivem Ausschlag bewegt sich das freie Ende nach hinten.

Für Unreal 5.9 das gemeinsame Skelett samt allen Teilen zusammen aktualisieren. Die ursprünglichen 64 Knochen bleiben in ihrer Grundhaltung. `strap_l`, `strap_r` und `cloth_top` hängen an `spine_04`, `cloth_hem` an `cloth_top`, `pouch_l` und `pouch_r` an `pelvis`. Die sechs Knochen auch bei verdeckter Hauptfigur auswerten. Den Clip auf der Hauptfigur bei einem Antritt einmal lokal additiv über die Körperbewegung legen. Als Basis dient die Referenzhaltung. Die erste und letzte Pose sind neutral. Den Einfluss auf die sechs genannten Knochen begrenzen und beim Wiederholen keine Ausschläge addieren. Die Teile folgen der Hauptfigur. Auslösung im Spiel, Übergänge beim Laufen und eine laufende Simulation in Unreal sind offen.

### Übergabe an Unreal 5.9

Die alten sieben Ausrüstungsdateien unter `art-source/export/spare/modules/` sind ersetzt. [sizes.json](../../art-source/export/spare/modules/sizes.json) enthält je Teil den Platz, die verdeckten Körperbereiche in `hides`, alle vier Detailstufen, Dreiecke und Byte. `Helmet` ersetzt `Head`, `Chest` ersetzt `Torso` einschließlich Schultern und Oberarmen, `Gloves` ersetzt `Hands` samt Unterarmen, `Legs` ersetzt `Hips` samt Hüfte, Oberschenkeln und Knien, `Boots` ersetzt `Feet` samt Unterschenkeln. Die Teile folgen dem gleichen Skelett mit 70 Knochen. Für Leader Pose die Grundfigur als Quelle behalten und die verdeckten Abschnitte ausblenden. Bei ausgeblendeter Quelle müssen deren Knochen weiter aktualisiert werden.

Jedes der 22 Teile hat auch eine eigene JSON-Datei mit demselben Namen wie seine nahe FBX. Beispiel [A01-Brust](../../art-source/export/spare/modules/SK_Spare_A01_Chest.json). Das Feld `hides` nennt den zu ersetzenden Bereich. Ein leeres Feld lässt alle anderen Teile sichtbar. `materials` nennt die Materialplätze, `seams` die Anschlüsse. `design` und `weight` sind beim Unteranzug und bei Zubehör leer. Alle drei geschlossenen Helme ersetzen das ganze Teil `Head` einschließlich Gesicht.

Für einen späteren anderen Kopf die Kette `spine_05 → neck_01 → neck_02 → head` beibehalten. Die Gelenke liegen in der Grundhaltung auf der Mittelachse in 147, 158, 162 und 166 cm Höhe. Die Verbindung bei 165 cm folgt mit vollem Gewicht `neck_02`. Die Oberkante des harten Kragens liegt im Nacken niedriger, damit der Hinterkopf beim Anheben Platz hat. Bei einem MetaHuman-Kopf muss die Anschlusskontur angepasst und die Bewegung separat getestet werden. Der erste Versuch ist für Garrity vorgesehen.

Für die wechselbare Figur gelten die `ue_reference_sockets` aus **modules/sizes.json**. Der Schaft liegt auf einer erhöhten Stütze, damit er beim Zielen den Oberarm freilässt. Daher weicht `Shoulder_R` vom älteren Vergleichsmodell ab. Die Umrechnung steht weiter unten. `Mount_Tags`, `Mount_Badge`, `Mount_NightVision`, `Mount_Pouches` und `Mount_Holster` sind für Anbauteile vorgesehen. Die letzten beiden haben bereits eigene Modelle mit Knochengewichten. Diese folgen direkt dem Skelett und brauchen keine zweite Befestigung. Die drei anderen sind zunächst Ansatzpunkte.

### Gemeinsame Oberflächen

Alle Varianten verwenden dasselbe Material `M_Spare`. Nur die Lebensanzeige hat mit `M_Health` ein eigenes Material. Alle drei Brustteile enthalten sie an derselben Stelle. Die früheren Materialplätze `M_Ochre`, `M_Bronze` und `M_Skin` sind entfallen.

- Die drei 1K-Bilder enthalten je 16 wiederholbare Kacheln mit 256 × 256 Pixeln. Keramik, Stahl, Gummi, rote Beschichtung, Ziermetall, Glas, Stoff und Leder gibt es jeweils in zwei Zuständen. Die stärker abgenutzten Kacheln liegen in der oberen Bildhälfte. Schmale Kanten, vordere Knieflächen, Ellenbogen und Sohlen bekommen mehr Abrieb. Die breiten Brustflächen bleiben ruhiger.
- Farbe und Verschleiß stehen in der Maske `FinishMask` direkt an den Flächenecken. Die Maske verwendet vier Byte je Ecke in Blender und ist in den FBX-Größen enthalten. Kein eigenes Bild je Set. Beim Import in Unreal die Vertexfarben aus der FBX übernehmen. Alte Modelle, alte Bilder und die neue Maske passen nicht zusammen.
- Für alle drei Texturen in Unreal bei der üblichen V-Achse nach unten `UV0 + VertexColor.A * float2(0, -0.5)` verwenden. In Blender gilt +0,5. Der Alphakanal wählt die abgenutzte Kachel, er steuert keine Transparenz. Einzeln gesetzte Kanäle R, G und B wählen Ocker, Bronze oder Haut. Für RGB `110` hat der orange Faktor aus `mixed_tints_linear` Vorrang. Bei diesem Wert ausschließlich die ungefilterte Grundfarbe mit (0,875 / 0,218 / 0,061) multiplizieren. Die Kachel für Abrieb wird weiterhin über Alpha gewählt. Für die gewählte Farbe den passenden Faktor unter `tints_linear` in [sizes.json](../../art-source/export/spare/modules/sizes.json) mit der linearen Grundfarbe multiplizieren. Bei drei Nullen bleibt diese unverändert. `M_Health` liest nur seinen eigenen Füllverlauf.
- [check_finish.py](../../art-source/lib/check_finish.py) prüft beim Rückimport die Kacheln und die Maske. Jede Fläche muss in einer Kachel bleiben und überall dieselben Schalterwerte haben. Glas bleibt frei von Abrieb. Die Gegenprobe mit einem absichtlich beschädigten Maskenwert schlug wie erwartet an. Bei A01 verwenden je nach Teil rund 6 bis 12 Prozent der Fläche außerhalb der festgelegten Kontaktzonen die abgenutzte Kachel. An den markierten Knie-, Ellenbogen- und Stiefelflächen ist sie durchgehend aktiv.

Für ein einzelnes Teil im Inventar den Mittelpunkt seiner sichtbaren Geometrie als Drehpunkt nutzen. Die FBX selbst behalten den gemeinsamen Ursprung am Boden.

### Prüfung

[interfaces.json](../../art-source/soldiers/interfaces.json) gibt für alle Sets Lage, Achse, Umfang, Radien, Überdeckung und Knochen in Blender-Koordinaten vor. An beiden Enden jedes Einsatzes werden alle 20 Punkte, die verbindenden Kanten und das Gewicht von 100 Prozent am festgelegten Knochen in allen Detailstufen geprüft. Unter den Außenplatten laufen die Stoffeinsätze weiter. Die Naht am Ellenbogen verbindet Brust und Handschuh. Die Handgelenknaht liegt innerhalb des Handschuhteils.

[envelopes.json](../../art-source/soldiers/envelopes.json) legt vorläufige Höchstmaße in der Grundhaltung fest. Pro Platz und Körperabschnitt gibt es einen unteren und oberen Grenzwert für X, den Betrag von Y und Z in Zentimetern. Ausschlaggebend ist der Knochen mit dem stärksten Einfluss auf den jeweiligen Punkt. Die Maße beruhen auf den ersten beiden Rüstungen und gelten auch für 03. Bei ausladenden Entwürfen wie 11 und 12 die Grenzen anhand der Bewegungen neu prüfen. Der Raum für Griff und Schaft wird mit der tatsächlichen Gewehrform getestet.

- Die gespeicherte Blender-Datei schaltet alle 1.024 Kombinationen der fünf Plätze einschließlich Unteranzug. Darunter sind 243 Kombinationen aus den drei Rüstungen ohne freie Stelle.
- Alle 88 FBX wurden zurückgelesen. Knochenhierarchie und vollständige Grundhaltung stimmen mit `SK_Spare.fbx` überein. Modell und Skelett haben Skalierung 1. Alle Teile verwenden zusammen zwei Materialnamen einschließlich der Lebensanzeige. In jeder der vier Detailstufen prüft das Skript die 160 möglichen Paare unterschiedlicher Plätze in sieben statischen Haltungen. Stehen, Rennen, Ausweichen, Zielen, Hocken, Liegen mit ausgestreckten Armen und Liegen mit aufgestützter Brust ergeben 4.480 Paarprüfungen. Beim Zielen kommt das Spielgewehr in höchster Detailstufe hinzu.
- Die Bodenprüfung mit der vorhandenen Bewegung `Fit` umfasst 5.368 Messungen an den 22 Teilen in vier Stufen. Die Grenze von 2 cm wurde eingehalten.
- Keine Lücke an den vorgeschriebenen Nahtpunkten und keine gemeldete Durchdringung außerhalb der Gelenkbereiche. Der Prüfbericht zählt auch die Überdeckungen innerhalb dieser Bereiche. Am Hals ist nur Überdeckung mit dem weichen Einsatz bis 8,5 cm Radius zulässig. Die alte feste Kragenkante von A01 löst bei der Gegenprobe einen Fehler aus. Für Taille, Ellenbogen und Knie gelten Prüfradien von 23, 12 und 16 cm um die jeweiligen Knochenanfänge. Eine absichtlich um 2 mm verschobene Naht und ein in die Brust versetzter Stiefel wurden erkannt.
- Die zusätzliche Prüfung [check_sway.py](../../art-source/soldiers/check_sway.py) liest die Bewegung zurück. Die 64 Körperknochen bleiben in Ruhe. 91 Zeitpunkte einschließlich halber Bilder in sieben Haltungen und vier Stufen ergeben 2.548 Prüfsituationen. Geprüft werden alle drei Brustvarianten und die Taschen gegen die übrige Figur einschließlich Holster, gegen ihre eigenen festen Teile und gegeneinander. An der eigenen Befestigung muss Kontakt bestehen. Nur dort sind Überschneidungen innerhalb von 1,55 cm Radius um die Achse bei höchstens 5,2 cm Abstand zur Mitte entlang der Achse erlaubt. Alle vier Stufen bestanden. Eine absichtlich gelöste Tasche und eine in die Hüfte versetzte Tasche lösten die erwarteten Fehler aus.
- Die Prüfung deckt keine beliebigen Übergänge, keine gemischten Detailstufen und keine sonstigen Überschneidungen innerhalb eines Teils ab. Die vollständige Passform des starren Holsters und die gemischte Figur in Unreal 5.9 sind offen. Weitere Sets folgen erst nach dem Mischtest in Unreal.

### Schulterkamera für 11 und 12

Vorschlag für Unreal 5.9, noch ohne Kameratest. Bei 11 die äußeren Aufsätze der Schulter auf der Kameraseite beim Anlegen der Waffe nach hinten absenken. Bei 12 die einzelnen Fächer des Helms zur Seite falten. Verdeckt danach noch ein Aufsatz den Bereich zwischen Kamera und Fadenkreuz, nur diesen Aufsatz für den eigenen Spieler kurz überblenden. Bei freier Sicht mit etwas Verzögerung zurückblenden, damit die Kante beim Atmen nicht flackert. Helm, Visier und Trefferflächen bleiben bestehen. Die Ansicht der Mitspieler ändert sich durch die lokale Ausblendung nicht.

Mit Brust 11 und Helm 12 zusammen beide Kameraseiten prüfen, auch an einer Wand, im Wechsel zwischen Stehen, Hocken und Liegen und beim Nachladen. Dabei müssen Zielpunkt und Lauf sichtbar bleiben. Die Schulter darf weder den Helm noch den Schaft schneiden.

### Speicherbedarf

Die Tabelle zeigt die gemessenen Quelldateien in Byte. Die letzte Spalte enthält die höchste Stufe bereits.

| Teil | Dreiecke nah | FBX nah | Vier FBX |
| --- | ---: | ---: | ---: |
| A01_Boots | 11.584 | 610.364 | 1.412.224 |
| A01_Chest | 23.388 | 1.070.828 | 2.273.584 |
| A01_Gloves | 21.792 | 1.078.844 | 2.282.528 |
| A01_Helmet | 8.010 | 467.292 | 1.149.888 |
| A01_Legs | 12.308 | 654.812 | 1.495.568 |
| A03_Boots | 7.904 | 471.724 | 1.161.440 |
| A03_Chest | 20.972 | 970.396 | 2.072.240 |
| A03_Gloves | 20.828 | 1.034.332 | 2.206.160 |
| A03_Helmet | 4.364 | 310.412 | 880.288 |
| A03_Legs | 8.720 | 515.740 | 1.237.056 |
| A05_Boots | 7.952 | 450.572 | 1.137.632 |
| A05_Chest | 26.172 | 1.178.460 | 2.450.576 |
| A05_Gloves | 21.156 | 1.044.524 | 2.227.792 |
| A05_Helmet | 4.636 | 311.468 | 891.888 |
| A05_Legs | 8.360 | 488.540 | 1.205.728 |
| Feet | 3.204 | 274.028 | 821.728 |
| Gear_Holster | 364 | 161.900 | 620.992 |
| Gear_Pouches | 1.876 | 219.148 | 717.184 |
| Hands | 10.628 | 606.252 | 1.435.984 |
| Head | 4.916 | 338.668 | 929.664 |
| Hips | 3.880 | 303.788 | 878.384 |
| Torso | 5.816 | 384.524 | 1.019.120 |

Die 88 FBX wiegen 30.507.648 Byte. Dazu kommen 37.015 Byte für die 23 JSON-Dateien und 5.357.383 Byte für den gemeinsamen Bildersatz. Vorher benötigten die drei Bilder 22.513.640 Byte.

### Größenvergleich für den Import

Für den ersten Packversuch die 22 Dateien mit dem Suffix `_LOD2.fbx` als jeweils einzige Stufe importieren. Grundkörper, Kopf, Taschen und Holster zählen einmal. Die hoch aufgelösten Modelle bleiben als Quellen und zum Vergleich im Repository. Die folgenden Werte gelten für fünf Rüstungsteile ohne Zusatzgeräte.

| Variante | Dreiecke LOD0 | Dreiecke LOD1 | Dreiecke LOD2 | Byte LOD2 |
| --- | ---: | ---: | ---: | ---: |
| [A01](bilder/spare-kit-A01-lod2.webp) | 77.082 | 29.292 | 15.016 | 1.478.780 |
| [A03](bilder/spare-kit-A03-lod2.webp) | 62.788 | 24.002 | 12.500 | 1.348.572 |
| [A05](bilder/spare-kit-A05-lod2.webp) | 68.276 | 26.030 | 13.472 | 1.403.548 |

Die verlinkten Bilder zeigen die zurückgelesenen kompakten Modelle. Kleinteile wie Finger, Nieten und die Helmöffnung verlieren sichtbar an Kontur. Für nahe Inventaransichten die höhere Stufe vergleichen.

Hochrechnung in dezimalen MB mit dem Mittelwert der drei gebauten Sets. In der Spalte mit eigenen Bildern teilt sich der Grundkörper den ersten Satz. Alle anderen Spalten verwenden einen gemeinsamen Bildersatz. Die Tabelle zählt ausschließlich Modelle und Bilder. Für die Bewegung der Ausrüstung kommen einmal 602.348 Byte hinzu.

| Sets | LOD2 geteilt | LOD2 eigene Bilder | LOD1 geteilt | LOD0 geteilt | Alle Stufen geteilt |
| --- | ---: | ---: | ---: | ---: | ---: |
| 3 | 10,94 MB | 21,66 MB | 13,21 MB | 18,30 MB | 35,87 MB |
| 10 | 20,81 MB | 69,03 MB | 27,76 MB | 43,17 MB | 92,06 MB |
| 12 | 23,63 MB | 82,56 MB | 31,92 MB | 50,28 MB | 108,12 MB |
| 36 | 57,48 MB | 244,99 MB | 81,80 MB | 135,55 MB | 300,80 MB |

Das geplante Paket umfasst zwölf Designs in je drei Gewichten. Die 35 MB für Spieler, Waffen und Begleiter gelten für das gepackte Spiel. Das lässt sich aus den Rohdateien nicht sicher ableiten. Vor allem bei 36 Sets bleibt der Packversuch in Unreal 5.9 entscheidend.

### Wechselbare Teile neu bauen

Aus dem Repo-Hauptordner. Die Prüfungen verwenden das feste Vergleichsmodell mit 70 Knochen und dessen Prüfbewegung aus dem Exportordner. Der Bau schreibt auch eine Kopie des gemeinsamen Bildersatzes in `atlas/`. Diese ist mit den drei vorhandenen Exportbildern bytegleich und wird im Repo nur einmal gespeichert.

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/build_kit.py -- /tmp/dchkit
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/check_kit.py -- /tmp/dchkit/modules /tmp/dchkit/contacts.json /tmp/dchkit/wardrobe.blend
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/check_sway.py -- /tmp/dchkit/modules /tmp/dchkit/AS_Spare_Sway.fbx
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -t 5 -b --factory-startup --python-exit-code 1 -P art-source/soldiers/show_kit_lod.py -- /tmp/dchkit/wardrobe.blend /tmp/dchkit/modules /tmp/dchkit/compact 2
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

1. Zuerst 01 Mittel und 03 Schwer in Unreal 5.9 mischen, auf die endgültigen Bewegungen übertragen und die Paketgröße messen. 05 bleibt als weiterer Vergleich erhalten. Beim Test der Einzelteile sind Beine und Stiefel von 03 bereits vorhanden. Für den erweiterten Test fehlen Brust 07 Leicht, Helm 07 Schwer und Handschuhe 11 Schwer. Die Reihenfolge für weitere vollständige Designs ist 04, 02, 08, 05, 07, 06, 10 und 09, dann 11 und 12 mit Kameratest. Bei 05 die vorhandene Studie mit der aktuellen Vorlage abgleichen.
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
