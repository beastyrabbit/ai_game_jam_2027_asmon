# 3D-Modelle: Stand und Übergabe

Stand 1. Januar 2027. Ob ein Modell gut aussieht, entscheidet der User. Die aktuelle Fassung setzt die Rückmeldung zu den Waffen und zu den Bewegungen der Käfer um.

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

## Spare, zweite Fassung

[Vergleichsbild mit Gewehr](bilder/spare-pose.webp) · [Nahansicht](bilder/spare-detail.webp) · [Vier Ansichten](bilder/spare-grid.webp) · [Rücken](bilder/spare-2.webp) · [Vorlage](../concept-art-figuren/3d/spare/vorlage.webp)

Die erste Figur links in `trupp-06.png` dient als Vorlage. Die Haltung und die Kamera sind nach Augenmaß angenähert. Der Helm sitzt tiefer im Kragen. Der Oberkörper hat einen breiteren Brustschutz, drei überlappende Bauchplatten und Ledergurte. Die Ärmel und Hosenbeine haben Falten, die Handschuhe einzelne Knöchelpolster. Die Oberschenkel sind vorn, seitlich und hinten gepanzert. Einige Kanten haben eingedrückte Stellen. Der Stoff liegt an den Ellenbogen noch regelmäßiger als in der Zeichnung. Auch die Gebrauchsspuren sind gleichmäßiger verteilt.

`art-source/soldiers/spare.blend` umfasst 26.974.290 Byte. Die Figur ist mit Helm rund 192 cm hoch, schaut nach +X und steht am Ursprung. Der Export in `art-source/export/spare` enthält vier Detailstufen mit 77.442 / 28.656 / 11.206 / 4.055 Dreiecken. 30.572.196 Byte mit Prüfbewegung, JSON und den drei eigenen Bildern. Das ist die Größe der Quelldateien vor dem Packen für Unreal.

- Die sieben Teile unter `modules/` sind eine alternative Importmöglichkeit für austauschbare Ausrüstung. Zusammen 4.057.919 Byte mit Größenliste. Nur die benötigten Varianten ins Spiel nehmen.
- **Materialwechsel.** Spare hat jetzt das eigene Material `M_Spare` mit drei 2K-Bildern im Exportordner, zusammen 22.513.640 Byte. `T_Spare_D` ist die Farbe mit sRGB, `T_Spare_N` die Struktur mit dem Grünkanal für Unreal und `T_Spare_ORM` enthält Schatten, Rauheit und Metallanteil ohne sRGB. Die Waffen behalten `M_Field` und ihre bisherigen 1K-Bilder. Für die Texturen von Spare verwendet `finish.py` drei CC0-Fotos. Quellen und Bearbeitung stehen in [KI und Assets](ki-und-assets.md).
- 64 Knochen, A-Pose, Wurzel `root`, `pelvis`, fünf Rücken- und zwei Halsknochen, Finger und Drehknochen. Eigene Proportionen. Zum Übertragen von Bewegungen in Unreal die Ketten für Rumpf, Kopf, Arme, Beine und Finger zuordnen und die Grundpose abgleichen. Der Aufbau folgt den Namen der Unreal-Mannequins. Er hat keine zusätzlichen IK- oder Korrekturknochen. Die Drehknochen sind für die Zuordnung vorhanden, die Panzerteile bewegen sich starr mit ihrem jeweiligen Gelenk.
- Die Lebensanzeige `M_Health` ist am Rucksack befestigt und separat austauschbar. UV0.U steigt von unten nach oben von 0 bis 1. Der gleiche Füllvergleich wie bei der Waffe funktioniert. Die Vorschau ist türkis, der ausgeschaltete Einsatz bleibt dunkel. Die endgültige Farbe und die Zeichen aus dem Interface legt das Spiel fest.
- Alle zwölf FBX wurden zurückgelesen. Die 64 Knochen, ihre Hierarchie und Grundstellung, die Namen der 28 Objekte in vier Stufen sowie Form und Bildkoordinaten der Lebensanzeige stimmen mit der ersten Fassung überein. `AS_Spare_Fit` ist weiterhin eine Prüfbewegung für die Gelenke. Keine neue Laufbewegung.
- Die Haltung mit Gewehr dient ausschließlich dem Vergleich. `portrait.py` lädt Entwurf 01 aus `art-source/weapons/arsenal.blend` nach dem Export. Die Prüfung vergleicht die Dreiecke aller sieben Teile der Figur mit den fünf Teilen des Gewehrs. In dieser einzelnen Haltung wurden keine Überschneidungen zwischen Figur und Waffe gefunden. Beim Schießen, Nachladen und Laufen muss der Griff in Unreal 5.9 separat abgestimmt werden. Auch die Übertragung von Bewegungen und die Anzeige im Spiel sind noch offen.

### Gewehr anlegen

Die sechs Ansatzpunkte gehören zum Spielgewehr der dritten Fassung (`SK_Rifle`). Der Bildvergleich oben zeigt weiterhin Entwurf 01. Für das Spielgewehr liegt die linke Hand 1,5 cm tiefer, damit der Handschuh Platz unter den Rippen hat.

| Spare | Gewehr | Verwendung in Control Rig |
| --- | --- | --- |
| `Weapon_R` an `hand_r` | `Grip_R` am Ursprung | Nur hier das Gewehr fest anbringen. |
| `Palm_L` an `hand_l` | `Foregrip_L` | Die Handfläche am Vordergriff ausrichten. Beim Nachladen den Einfluss lösen. |
| `Shoulder_R` an `clavicle_r` | `Stock` | Beim Anlegen den rechten Arm so führen, dass der Schaft die Schulterplatte trifft. Die Schulter bleibt ein Ziel ohne zweite Befestigung. |

In `spare.blend` und `rifle.blend` sind die Punkte als Pfeile an den Knochen befestigt. In Blender die Einblendungen aktivieren. Die FBX bleiben unverändert. Unreal muss die Punkte aus `ue_reference_sockets` in [Spare.json](../../art-source/export/spare/Spare.json) und [Rifle.json](../../art-source/export/rifle/Rifle.json) übernehmen. Die Dateien ergänzen den Import, sie erzeugen keine automatischen Sockets.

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

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/spare/modules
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

1. Neue Fassung beurteilen lassen.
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
