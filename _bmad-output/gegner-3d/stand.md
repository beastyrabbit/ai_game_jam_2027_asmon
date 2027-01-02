# Gegner im Spielkern

[Unreal-Testpaket Läufer 03 und Hochrechnung](laeufer-ue.md) · [Fernstufen](laeufer-ue-stufen.webp) · [Wechsel](laeufer-ue-wechsel.webp)

[Läufer 03 · Muster zur neuen Qualitätsvorgabe](laeufer-03.md) · [Tageslicht](laeufer-03-tag.webp) · [4096 und 2048](laeufer-03-aufloesung.webp) · [Vergleich](laeufer-03-vergleich.webp)

Die bisherigen optischen Abnahmen sind zurückgenommen. Die folgenden Zahlen zur Lieferung 02 gelten weiterhin für die technische Integration. Das neue Muster wird separat beurteilt.

[Brutling und Eier in H8](brut.md)

Die Modelle sind Vorschläge zur Sichtprüfung. Einbau, Trefferzonen, Effekte, Sichtbarkeit im Sumpf und Messung im gepackten Spiel liegen noch vor uns. Stand der Spieldaten auf `jam/gegner` war `8d018020`. Alle Maße hier sind Zentimeter vor Skalierung im Spiel. +X zeigt nach vorn, Z nach oben, der Ursprung liegt am Boden.

## Übergabe der vier Gegner

[Sichtvergleich auf 50 m](kernwald-50m.webp) · [Importordner](../../art-source/export/enemies/) · [Quellen](../../art-source/enemies/) · [Werkzeuge und Herkunft](ki-und-assets.md)

Für die vier Grundfiguren und ihre Varianten die Ordner Shepherd02, Shooter02, Runner02 und Spitter02 und die zwei Bildordner `stock02` und `husk02` übernehmen. Frühere Fassungen sind zum Vergleich erhalten. Zusammen 34 FBX und 23 PNG mit 24.458.641 Byte vor dem Packen. Mit allen Begleitdaten im Export sind es 24.515.509 Byte. Die vier Blender-Quellen und die Bilder und Filme aus der Dokumentation gehören nicht ins Spiel.

| Figur | FBX in Byte | Nah | Mittel | Fern | Sehr fern | Takes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Hirte | 7.292.416 | 59.855 | 18.322 | 8.306 | | 9 |
| Schütze | 6.268.288 | 44.391 | 15.590 | 7.112 | | 10 |
| Läufer | 4.335.660 | 19.980 | 9.699 | 4.370 | 1.348 | 13 |
| Spucker | 4.281.836 | 24.979 | 9.699 | 4.370 | 1.365 | 11 |

Die Dreieckszahlen gelten pro Tier ohne lose Teile. Die Prüfdaten zählen 24.417 Messungen in Blender nach erneutem FBX-Import. Die jeweiligen Gruppen und Ausnahmen stehen bei der Figur. Es gibt keine Garantie für jede Zwischenstellung und verdeckte Verbindung. Die Waldvergleiche sind Montagen. Eine Prüfung der Unterscheidbarkeit von Verbündeten, der Bewegungsübergänge und der Leistung in Unreal steht aus. Die folgenden Befehle verwenden Blender 5.3.1 und für die Auswertung Python mit Pillow.

```sh
nice -n 16 python art-source/enemies/audit02.py
```

## Alter Läufer und Ätzspucker

[Umrisse auf 50 m](staerkere-50m.webp) · [Alter Läufer](alter-laeufer-02.webp) · [Ätzspucker](aetzspucker-02.webp) · [Läufer im Wald](alter-laeufer-02-kernwald.webp) · [Ätzspucker im Wald](aetzspucker-02-kernwald.webp)

Beide stärkeren Formen stecken in den vorhandenen Netzen. Beim Import die Morph Targets auf allen vier Stufen übernehmen und Scheitelfarben einschließlich Alpha einlesen. Alle Ziele starten auf null. Pro Instanz nur das genannte Ziel auf eins setzen. Der Größenfaktor aus den Spieldaten gilt einmal. Die drei Studioansichten zeigen Grundform, stärkere Form und Ankündigung mit ähnlicher Bildgröße. Im Wald gilt die Spielgröße. Die Aufnahme ist eine Montage unter zwei Sonnen.

| Spielkennung | Netz | Formziel | Faktor | Umriss in Pixeln auf 50 m | Flüssigkeit in linearem RGB |
| --- | --- | --- | ---: | --- | --- |
| runner | Runner02 | keines | 1 | 64 × 37 | Bernstein |
| runner_old | Runner02 | Elder | 1,45 | 93 × 70 | 0,55 / 0,10 / 0,95 |
| spitter | Spitter02 | keines | 0,95 | 66 × 34 | Bernstein |
| spitter_caustic | Spitter02 | Caustic | 1,2 | 83 × 55 | 0,12 / 0,90 / 0,72 |

Beim alten Läufer spreizen sich die vernarbten Platten über den Schultern. Der Ätzspucker trägt einen hohen, ungleichmäßigen Kamm hinter der Mündung. Größe und Lage der Schwachstelle am Grundnetz bleiben erhalten. Die Spiellogik für Treffer, Effekte und abgetrennte Teile muss den Instanzfaktor und die Farben übernehmen. Die losen Platten behalten nach dem Abtrennen die Form der mittleren Grundstufe.

Die Werte stehen unter `variants.Elder` und `variants.Caustic` im jeweiligen Importbericht. Nur für diese beiden Varianten bei Carapace, Ivory und Lining die Grundfarbe mit `dye` multiplizieren. Aus dem linearen Alpha von Wear zwei Gewichte bilden. Bewuchs ist `saturate(1 - 2 * a)`, Narben sind `saturate(2 * a - 1)`. Erst mit dem Bewuchsgewicht zu `growth` und Rauheit 0,82 überblenden, dann mit dem Narbengewicht zu `scar`. Für Resin die Farbe `resin` mit dem Blaukanal des vorhandenen Harzbildes multiplizieren. Diese Farbe mit `emission` für das Eigenleuchten skalieren. Die Grundformen ignorieren das zusätzliche Alpha. Die Vorschau baut diese Materialvarianten mit elder02.py auf.

Nach erneutem FBX-Import stimmen die Grundpositionen, Flächenecken, Normalen, RGB-Werte, UVs, Materialplätze, Gewichte und bisherigen Formziele aller acht Netze mit dem Stand vor der Erweiterung überein. Das Skript compare02.py vergleicht zwei Exportordner. Die acht Netze speichern identische Normalen nur einmal und referenzieren sie über Indizes. Die Animationen und Texturen blieben bytegleich. Die Prüfung umfasst die einzelnen Formziele bei voller Stärke. Mischungen sind im Spiel nicht vorgesehen.

Mit Hatchling02 und BroodEgg02 umfasst der Export 43 FBX, 23 PNG und 26.304.093 Byte vor dem Packen. Einschließlich der Begleitdaten sind es 26.373.848 Byte. Die vier ursprünglichen Figuren samt stärkeren Formen bleiben unter 25 MB. Ein Test der Materialschaltung und der Erkennbarkeit in Unreal steht aus.

## Spucker 02 · A4

[Probe](spucker-02-probe.webp) · [Ruhe und Angriff](spucker-02.webp) · [Kernwald](spucker-02-kernwald.webp) · [Blender](../../art-source/enemies/Spitter02.blend) · [Importdaten](../../art-source/export/enemies/Spitter02/Spitter02.json) · [Kontakte](../../art-source/export/enemies/Spitter02/checks.json) · [Bewegungsvergleich](../../art-source/export/enemies/Spitter02/pose_error_cm.json)

Die trichterförmige Lippe ist von vorn hell umrandet. Der goldene Kehlsack schwillt an. Falten und Adern bewegen sich auf demselben Knochen mit. Die kurzen Rückenplatten lassen den Fühlern und den angewinkelten Hinterbeinen Platz. Die Mündung liegt im Bindestand bei (114,91 / 0 / 131,54) an `head`. Die Schwachstelle sitzt bei (76,68 / 0 / 71,28) an `organ`. Beim Einbau diese Punkte mit den jeweiligen Knochen mitführen. Den Schuss und die Flüssigkeit übernimmt das Spiel.

- Ursprüngliche Größe rund 295,1 × 282,0 × 160,1 cm. 51 Knochen und elf unveränderte Takes. Spit öffnet den Trichter vor dem Schuss an Bild 26 von 45, nach rund 0,87 s. Die ersten 26 Bilder liefern die Ankündigung. Die bisherigen Zeiten im Spiel beibehalten. Walk und Run haben 116 und 531 cm/s vor Skalierung.
- 6.120 Messungen für beide Formen in allen vier Detailstufen ohne Schnitte zwischen den gleichen Gruppen wie beim Läufer. Tiefster Punkt zwischen 2,34 mm und 2,19 cm über dem Boden, der größte Abstand beim Rennen. Die Abweichung der gemessenen Knochenpunkte der elf Bewegungen beträgt höchstens 0,0017 mm an den ganzen Bildern. Die Innenseite des Trichters, Augen, Kehlsack und die Verbindungen mit dem Rumpf sind keine getrennten Prüfgruppen.
- 3.822.940 Byte für die vier Netze und eine Bewegungsdatei, dazu 458.896 Byte für acht lose Teile. Der Spucker teilt alle zehn Bilder mit dem Läufer. Für den Nachbau in den Käferbefehlen `Runner` durch `Spitter` und `Runner02` durch `Spitter02` ersetzen.

### Bruchstücke beider Käfer

Die sechs Beine und zwei Flügelplatten je Tier sind als statische Einzelnetze der mittleren Stufe mit den bisherigen Drehpunkten exportiert und noch einmal eingelesen. [Läufer](../../art-source/export/enemies/Runner02/fragments.json) und [Spucker](../../art-source/export/enemies/Spitter02/fragments.json) enthalten Namen, Drehpunkte und Maße in Byte und Dreiecken. Beim Läufer ist die Grundform Kalk exportiert. Bei den Varianten übernimmt das Spiel Größe und Materialfarbe. Die statischen Bruchstücke tragen keine Morphs. Für den Nachbau nach dem Käferexport jeweils den Figurenordner angeben.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/pieces02.py -- /tmp/mire/Runner02
```

## Läufer 02 · A1

[Probe](laeufer-02-probe.webp) · [Drei Varianten und Angriffsankündigung](laeufer-02.webp) · [Sicht im Kernwald](laeufer-02-kernwald.webp) · [Blender](../../art-source/enemies/Runner02.blend) · [Importdaten](../../art-source/export/enemies/Runner02/Runner02.json) · [Kontakte](../../art-source/export/enemies/Runner02/checks.json) · [Bewegungsvergleich](../../art-source/export/enemies/Runner02/pose_error_cm.json)

Die beiden hohen Rückenplatten und der goldene Rücken bleiben die Erkennungszeichen. Die angehobene Unterkante lässt den Beinen mehr Platz als die Probe. Für die Gruppe reichen ein Netz je Stufe, zwei Morph Targets und eine Farbe für die äußeren Platten, die Hörner und die Plattenunterseite. Das Spiel wählt pro Tier eine Zeile aus. Die Größen sind Vorschläge für die Instanzen, die Grundmaße des Imports bleiben gleich.

| Variante | Morph auf 1 | Größe | Multiplikator in linearem RGB |
| --- | --- | --- | --- |
| Kalk | keiner | 1 | 1 / 1 / 1 |
| Schilf | Reed | 0,93 | 0,49 / 0,79 / 0,63 |
| Feuerstein | Flint | 1,07 | 0,68 / 0,78 / 1,36 |

- 19.980 / 9.699 / 4.370 / 1.348 Dreiecke. 3.839.452 Byte für fünf FBX und 810.710 Byte für die zehn gemeinsamen Bilder. In Ruhe 273,2 × 261,1 × 170,7 cm. 51 Knochen und die 13 Takes des Läufers mit unveränderten Namen, Laufzeiten und 30 Bildern pro Sekunde. Alle Bewegungen sind in einer AS-Datei. Idle, Walk, Run und ChargeRun sind Schleifen. ChargeWarn kündigt 24 Bilder lang an. AttackLunge trifft bei Bild 12 bis 13. Blink und Snap sind lokale additive Bewegungen mit Bild 0 als Referenz. Die neuen FBX haben eigene Dateinamen.
- Die Bindematrizen und Eltern stimmen in den vier neu eingelesenen Netzen mit dem alten FBX überein. Für die ursprünglichen Anfangs- und Endpunkte jedes Knochens weicht der neue AS-Import in keinem ganzen Bild um mehr als 0,002 mm von der alten Blender-Bewegung ab.
- Die Prüfung erfasst alle halben Bilder für alle vier Formen auf allen vier Stufen. Die sechs Beine, Kopfgruppe und zwei Rückenplatten werden paarweise geprüft. Bei Schilf und Feuerstein werden nur Paare mit geänderten Platten erneut geprüft. Bei 12.816 Messungen gab es keine Schnitte zwischen den geprüften Paaren. Der Abstand zum Boden reicht von 0,7 mm bis 3,30 cm in der kurzen Flugphase bei ChargeRun. Die Prüfung umfasst keine innenliegenden Gelenke, Organe und Anschlüsse an den Rumpf, keine Teile innerhalb derselben Gruppe und keine Übergänge zwischen Clips. Die acht Bruchstücke ergänzen 496.208 Byte. Spieltest und Messung im Schwarm stehen aus.

### Gemeinsame Käferwerkstoffe und Nachbau

Die eigenen Bilder in [husk02](../../art-source/export/enemies/husk02/) sind ohne sRGB zu laden. Für jedes Material `M_Husk_*` das Bild `T_Husk_*` verwenden. X und Y der Tangentennormale liegen in Rot und Grün. Für Unreal Grün invertieren, beide Werte auf −1 bis +1 abbilden, Z auf 1 setzen und normalisieren. Blau multipliziert die lineare Scheitelfarbe `Wear`, Alpha ist die Rauheit. Normalenstärke 1,48 als Blender-Richtwert. Die Tönung der Varianten betrifft Carapace, Ivory und Lining. Facet und Resin haben eine Glanzschicht, Resin leuchtet mit Faktor 1,18. Die Blenden und das innere Gewebe gehören zum Tier.

Die Vergleichsbilder verwenden auf 25 m LOD1, ab 40 m LOD2 und erst über 80 m LOD3 als Startwert für den Test. Freie Sicht im Kernwald mit der gleichen Kamera wie beim Hirten. Die Silhouette ist hier zu sehen. Für den Vergleich mit Verbündeten fehlt die Spielszene.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/carapace02.py -- Runner /tmp/mire/probeA1
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/swarm02.py -- Runner /tmp/mire/Runner02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify_swarm02.py -- /tmp/mire/Runner02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/bind_check02.py -- /tmp/mire/Runner02
```

## Schütze 02 · Bewegung

[Ruhe, Zielen, Rückstoß und Nachladen](schuetze-02.webp) · [Film](schuetze-02-bewegung.mp4) · [Kernwald](schuetze-02-kernwald.webp) · [Blender](../../art-source/enemies/Shooter02.blend) · [Importdaten](../../art-source/export/enemies/Shooter02/Shooter02.json) · [Prüfung](../../art-source/export/enemies/Shooter02/checks.json)

Die Schützenprobe aus `2764228a` wurde mit längerem Lauf und größerem Trichter aus hellem Knochen ausgearbeitet. Der Schütze hält den Schaft in Ruhe tief und hebt ihn beim Zielen an die Schulter. Das helle Ende rechts vom Körper bleibt bei 50 m sichtbar. Es leuchtet nicht selbst. Die kleinere Figur trägt eine flachere dunkle Jacke und Patronen am Gürtel. Für Rauch und Schussknall das Ereignis an `gear` bei (164,3 / −24 / 96) in Modellkoordinaten verwenden. Die Mündung zeigt in +X.

- 44.391 / 15.590 / 7.112 Dreiecke, 6.268.288 Byte zusätzlich zum Hirten. Alle Texturen sind bytegleich mit den entsprechenden Bildern in `stock02`. Alle 41 Knochen, deren Eltern und Bindematrizen wurden an jeder Stufe mit dem importierten Hirten verglichen. Die Schlauchknochen und die Kapsel bleiben ohne Netz.
- Zehn Takes mit 30 Bildern pro Sekunde. Idle, Walk, Run und Cover sind Schleifen. Wie beim Hirten entsprechen die Schritte 41,25 und 100 cm/s vor Skalierung. Für 440 cm/s aus den Daten ist die Schrittlänge im Spiel anzupassen. Hit und Death sind einmalig. Für einen Einzelschuss Aim über 32 Bilder, Shot über 12 Bilder und Reload über 54 Bilder verwenden. Schuss zum Beginn von Shot. Alternativ bündelt Attack das Anlegen und den Schuss an Bild 32, nach 1,07 s. Die 1,8 s Nachladen zeigen Kippen, Öffnen und Schließen des Schlosses. Eine einzelne Patrone wird nicht von Hand eingesetzt. Der Spielcode steuert Knall, Rauch, Treffer und die tatsächliche Pause.
- 2.718 Messungen der importierten FBX im Abstand halber Bilder. Keine Schnitte zwischen den geprüften Paaren. Hände gegen Gewehr eingeschlossen. Beim Fallen reichen die Abweichungen von 0,17 mm unter bis 2,49 mm über dem Boden. Ausgenommen sind feste Verbindungen, der Drehpunkt des Schlosses, die Lider, Haut unter Kleidung und Übergänge zwischen Takes. Keine Prüfung in Unreal.
- Startwerte für beide Kröten bei der Kamera des Tests sind Nahstufe bis 12 m, Mittelstufe bis 40 m und Fernstufe darüber. Der Test zeigt bei 25 m die mittlere, bei 50 und 80 m die fernste Stufe. Die Werte nach Sichtfeld und Auflösung im Spiel anpassen.

### Nachbau des Schützen

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/probe02.py -- /tmp/mire/scout full mesh-only
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/marksman02.py -- /tmp/mire/scout/Shooter02.blend /tmp/mire/Shooter02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify02.py -- /tmp/mire/Shooter02
```

## Schütze 02 · Probe

[Vorlage B und Probe](schuetze-02-probe.webp) zeigen Kopf, Schulter, beide Hände und Gewehr. Der Schütze trägt eine flachere Rüstung und führt das Gewehr in der Ruhehaltung tiefer. Die Kapsel entfällt.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/probe02.py -- /tmp/mire/probe
```

## Hirte 02 · Bewegungsfassung

[Kurzer Film](hirte-02-bewegung.mp4) · [50 m vor Schirmbäumen](hirte-02-50m.webp) · [Blender](../../art-source/enemies/Shepherd02.blend) · [Importdaten](../../art-source/export/enemies/Shepherd02/Shepherd02.json) · [Messungen](../../art-source/export/enemies/Shepherd02/checks.json)

Main hat die Bewegungsfassung aus `beb2aa1f` für den Einbau angenommen. Nah und Mittel bleiben unverändert. Im Fernnetz sind Kopf und Schulterkanten heller. Nach der Prüfung von `702bbb29` wurde der warme Farbanteil an den Kanten verringert. Die Kapsel wird über dem Sockel um bis zu 19 Prozent breiter und etwa 2,5 cm höher. Die Prüfung aller drei FBX mit den bisherigen Takes ergab dieselben Kontaktwerte.

[25, 50 und 80 m](hirte-02-kernwald.webp) · [Volles Bild bei 50 m](hirte-02-feld.webp) · [Punktlicht aus und an](hirte-02-licht.webp)

Das Feldbild ist eine Montage auf der eigenen Waldansicht aus `183cb813`. Das neu importierte Netz steht mit Faktor 1,35 im Licht der beiden Sonnen bei 156° und 163°. Gleiche Brennweite von 23 mm bei 36 mm Sensorbreite, gleicher Bildmaßstab und eingezeichneter Bodenschatten. Die Ausschnitte zeigen die Originalpixel. Die Figur misst 94, 48 und 30 Pixel in der Höhe. Pflanzen verdecken sie hier nicht. Ob sich Freund und Feind im Spiel unterscheiden, bleibt zu prüfen.

Für den Einbau enthält `capsule_light` die Startwerte des Punktlichts. In Ruhe bei (−23 / 33 / 138) im Modellraum vor Skalierung, am Knochen `capsule` befestigen. Bernsteinfarbenes Licht mit sRGB (255 / 153 / 49), 375 lm, Quellradius 4 cm und Reichweite 115 cm. Beim Zerstören deaktivieren. Das Testbild zeigt im Schatten links den leuchtenden Kern allein und rechts zusätzlich das Punktlicht. Die Blender-Leistung ist eine Annäherung. Das Spiel muss das Licht noch anlegen.

Main hat die Oberfläche aus `83c32489` als Grundlage akzeptiert. Danach kamen der flache Übergang von den Schulterplatten zum Nacken, dunklere Gelenke, weniger Glanz, eine tiefer gefärbte Kapsel sowie die neuen Finger, Stiefel und Schienen hinzu. Der ausgeschnittene Griff folgt der Stabachse. Der Schurz, die Kehle, beide Lider, die freie Hand und die 16 Schlauchglieder bewegen sich mit.

- 41 Knochen und 59.855 / 18.322 / 8.306 Dreiecke. Die vier FBX-Dateien und die 13 Bilder in [stock02](../../art-source/export/enemies/stock02/) belegen gemeinsam 8.762.147 Byte. Nur die jeweils aktuelle Fassung ins Spiel übernehmen.
- Idle, Walk, Run und Cover sind Schleifen. Ein Schrittzyklus bewegt die Füße bei Walk über 44 cm und bei Run über 60 cm, entsprechend 41,25 und 100 cm/s vor Skalierung. Die Spielgeschwindigkeit von 410 cm/s braucht Anpassung. Attack holt bis Bild 32 aus. Die Spitze senkt sich bei Revive zum Ziel. Die Spielmechanik übernimmt Strahl und Wiederbelebung nach 2,8 Sekunden. Cancel führt aus der Zielhaltung zurück. Hit und Death schließen das Set ab.
- Die Kapsel samt Beschlägen hängt am Knochen `capsule`. Der Sockel bleibt am Brustkorb. Der Ansatz für den Strahl liegt auf `gear` in Ruhe etwa bei (75,7 / 53,4 / 133,4). Für die Zielrichtung die lokale Stabachse (0,104 / 0,084 / 0,991) mitdrehen. Bei zerstörter Kapsel deren Knochen ausblenden und den Effekt abschalten.
- Materialien `M_Fen_*` verwenden `T_Fen_*` ohne sRGB. Die Kanäle folgen der Beschreibung zu Fassung 01. Lining teilt das Bild mit Hide. Die Rauheit der Haut wird mit dem Alpha von Wear multipliziert. Metallwerte für Messing, Kupfer und Stahl sind 0,85 / 0,79 / 0,65. Die Blender-Schaltung reduziert sie an Grünspan und Rost. Der Kern leuchtet mit Faktor 1,73 und dunkelt an den Rändern ab. Die Schaltung für Glas, Kern und Metall muss in Unreal nachgebaut werden.
- Alle drei Netze und die neun Takes wurden in Blender neu eingelesen. In 2.763 Messungen im Abstand von halben Bildern fanden sich keine Schnitte zwischen den geprüften beweglichen Gruppen. Der Griff, der Schlauch und die Kapsel wurden auch gegen den Körper geprüft. Die Sohlen stehen in den aufrechten Clips am Boden. Beim Umfallen reichen die Abweichungen von 0,17 mm unter bis 4,99 mm über dem Boden. Die Prüfung deckt keine Übergänge zwischen Takes ab. Unter Rüstungsteilen und an festen Verbindungen überlappen sich noch Flächen. Blinzeln, die Fassung, der Schurzansatz und benachbarte Schlauchglieder sind keine getrennten Kollisionspaare.
- Für den älteren Vergleich aus `beb2aa1f` steht das erneut geladene fernste Netz mit Spielskalierung 1,35 in einer eigenen Blender-Testszene. Abstand 50 m, horizontales Sichtfeld 90°, 1.920 × 1.080 Pixel. In Unreal fehlen noch Prüfung gegen Verbündete, Bewegung im tatsächlichen Licht, Trefferzonen und Effekte. Die Kapsel bleibt als heller Punkt von rund vier Pixeln Breite erkennbar. Der Körper hebt sich gegen die dunklen Wurzeln nur schwach ab. Der Film zeigt das Modell ohne Partikel.

### Nachbau der Bewegungsfassung

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/surface02.py -- /tmp/mire/rest mesh-only
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/puppet02.py -- /tmp/mire/rest/Shepherd02.blend /tmp/mire/Shepherd02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify02.py -- /tmp/mire/Shepherd02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/screen02.py -- /tmp/mire/Shepherd02/Shepherd02.blend /tmp/mire/film film
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/fen02.py -- /tmp/mire/Shepherd02 /tmp/mire/test
```

## Hirte 02 · Frühere Oberflächenprobe aus 83c32489

[Vorlage links und Modell rechts](hirte-02-oberflaeche.webp) · [Kopf und Kapsel](hirte-02-details.webp) · [Schlauch und Rücken](hirte-02-ruecken.webp)

Main hat die gebeugte Haltung aus `e1047d0b` freigegeben. Jetzt liegen die kleinen Augen weiter auseinander und unter kräftigen Brauen. Breite Fingerkuppen, Schwimmhäute, schwere Stiefel und einzelne Schuppen prägen den Umriss. Der Stab aus Wurzelholz, Kupferrohr und Knochen trägt ein Handventil. Der Schlauch verbindet es mit der einzigen Kapsel. Die alte Winde ist nur noch auf der Zeichnung zu sehen.

Die damalige Probe hatte 59.900 Dreiecke. Die Bilder dokumentieren die Sichtprüfung vor den Änderungen für die Bewegungsfassung.

## Hirte 02 · Körperstudie

[Zeichnung, Vorderansicht und Seite](hirte-02-form.webp) · [Blender-Skript](../../art-source/enemies/stance.py)

Die erste Fassung steht zu aufrecht. Für die zweite Fassung sitzt der Kopf zwischen den vorgezogenen Schultern. Der Rücken wölbt sich über die Hüfte, die Knie sind gebeugt und die Füße versetzt. Der vorgestreckte Arm zeigt die Reichweite und die offene Hand die Spreizung der Finger. Die grauen Flächen markieren die Größe der späteren Rüstung. Sie sind noch keine beweglichen Teile.

Die Form ist ein dichter, statischer Entwurf zur Beurteilung. Die Figur trägt in dieser Ansicht noch keinen Stab und keine Kapsel. Die Prüfung der ersten Fassung gilt nur für den alten Export. Für die Überarbeitung sind bis zu 60.000 Dreiecke nah und 10 MB Importdateien als Grenze gesetzt.

Die folgende Anweisung erzeugt die Arbeitsdatei `ShepherdForm.blend` und die Ansichten direkt aus den Quelldaten.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/stance.py -- /tmp/mire/form
```

## Hirte 01 · Erster technischer Stand

[Probe neben der Zeichnung](hirte-probe.webp) · [Ganzer Körper](hirte.webp) · [Wiederbeleben](hirte-stab.webp) · [Blender](../../art-source/enemies/Shepherd.blend) · [Export](../../art-source/export/enemies/Shepherd/Shepherd.json) · [Prüfung](../../art-source/export/enemies/Shepherd/checks.json)

Die Schuppenrüstung, Stirnfalten und breiten Finger folgen Entwurf B. Die Winde, lose Leine und Handplatte sind entfallen. Die gegabelte Stabspitze ist ein eigener Vorschlag. Die Kapsel mit ihren Beschlägen hängt vollständig am Knochen `capsule`. Der Sockel bleibt am Brustkorb. Bei Zerstörung diesen Knochen ausblenden, die Wiederbelebung abbrechen und den Spielstrahl abschalten. Der Schlauch hat 16 bewegliche Glieder. Das Modell hat genau eine leuchtende Kapsel.

- Mittelpunkt der Kapsel in Ruhe bei (−11, 37, 143), Radien etwa (10,4 / 10,4 / 17,2). Für den Energiestrom auf `gear` einen Anschluss an der Spitze setzen, in Ruhe bei (43, 46, 162). Beim Einbau diese Punkte mit den Knochen bewegen. Die Platzhalter des Spielcodes sitzen anders. Den dortigen einfachen Schlauch ausblenden.
- 42 Knochen, 44.212 / 16.233 / 8.330 Dreiecke, 5.133.632 Byte FBX. Die neun Bilddateien in `stock` erhöhen den ersten Export zusammen auf 6.484.792 Byte. Die Quellen, Prüfprotokolle und Ansichten kommen nicht ins Spiel.
- 2.763 Messpunkte über alle Stufen. Die größte Abweichung unter den Boden war 0,43 mm. Der höchste gemessene Abstand zum Boden war 4,55 mm. Zwischen Stab und Armschiene sowie zwischen Stab und Schlauch außerhalb des Anschlusses wurden keine Schnitte mehr gefunden.
- Bei 30 Bildern pro Sekunde laufen Idle, Walk, Run und Cover in Schleife. Attack kündigt die Stabwelle bis Bild 32 an. Hit und Death sind einmalig. Revive dauert 84 Bilder oder 2,8 Sekunden. Die Spitze senkt sich zum Ziel, das Spiel steuert den goldenen Strahl. Cancel löst die Haltung in 22 Bildern auf.
- Die Schritte laufen auf der Stelle. Für Walk 48,75 und für Run rund 113,3 cm/s vor Skalierung ansetzen. Die höhere Bewegungsgeschwindigkeit aus den Spieldaten braucht Anpassung der Schrittlänge oder der Abspielgeschwindigkeit im Spiel.

## Gemeinsame Übergabe

Die FBX mit Präfix SK enthalten das Netz und den Bindestand. Die Datei AS pro Figur enthält alle benannten Takes ohne Netz. Beim Import alle Takes übernehmen, am gemeinsamen Skelett zuordnen und Namen ohne vorangestellten Armature-Teil verwenden. Die Blender-Dateien enthalten eingebettete Bilder und die Aktionen.

Die Materialnamen beginnen mit `M_Mire_`. Im gemeinsamen Ordner [stock](../../art-source/export/enemies/stock/) trägt die passende Textur denselben Schluss. Ohne sRGB laden. Rot und Grün speichern die Tangentennormale von 0 bis 1. Für Unreal Grün invertieren, beide Werte auf −1 bis +1 abbilden, Z auf 1 setzen und normalisieren. Blau multipliziert die lineare Scheitelfarbe `Wear`. Alpha liefert die Rauheit. Metallanteil für Brass 0,84 und für Plate 0,68. Amber leuchtet mit der 2,6-fachen Grundfarbe. Die Blender-Datei zeigt die Schaltung und die Glanzschicht.

Die Prüfung liest jedes Netz und alle Takes in Blender neu ein. Sie prüft Schleifen, Dauer, minimale Höhe und Schnittpaare der beweglichen Dreiecksgruppen alle halben Bilder. Haut an Gelenken, Lider am Kopf, Fassungen und die Finger am Griff haben Kontakt. Die JSON-Dateien enthalten die tatsächlich gefundenen Materialpaare. Starre Verbindungen innerhalb einer Gruppe, Zeitpunkte zwischen den Messungen, Übergänge zwischen Clips und Unreal sind davon nicht erfasst. Eine Garantie für vollständige Durchdringungsfreiheit gibt es damit nicht.

### Nachbau in einem leeren Ausgabeordner

Für die Probe am Ende des ersten Befehls `probe` ergänzen. Blender 5.3.1, fünf Rechenthreads.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/build.py -- Shepherd /tmp/mire/Shepherd
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/check.py -- /tmp/mire/Shepherd
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/studio.py -- /tmp/mire/Shepherd Revive 33
```
