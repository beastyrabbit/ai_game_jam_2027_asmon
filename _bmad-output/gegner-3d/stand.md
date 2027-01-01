# Gegner im Spielkern

Die Modelle sind Vorschläge zur Sichtprüfung. Einbau, Trefferzonen, Effekte, Sichtbarkeit im Sumpf und Messung im gepackten Spiel liegen noch vor uns. Stand der Spieldaten auf `jam/gegner` war `8d018020`. Alle Maße hier sind Zentimeter vor Skalierung im Spiel. +X zeigt nach vorn, Z nach oben, der Ursprung liegt am Boden.

## Hirte 02 · Oberfläche in Ruhe

[Vorlage links und Modell rechts](hirte-02-oberflaeche.webp) · [Kopf und Kapsel](hirte-02-details.webp) · [Schlauch und Rücken](hirte-02-ruecken.webp) · [Blender](../../art-source/enemies/Shepherd02.blend) · [Nachbau](../../art-source/enemies/surface02.py)

Main hat die gebeugte Haltung aus `e1047d0b` freigegeben. Jetzt liegen die kleinen Augen weiter auseinander und unter kräftigen Brauen. Breite Fingerkuppen, Schwimmhäute, schwere Stiefel und einzelne Schuppen prägen den Umriss. Der Stab aus Wurzelholz, Kupferrohr und Knochen trägt ein Handventil. Der Schlauch verbindet es mit der einzigen Kapsel. Die alte Winde ist nur noch auf der Zeichnung zu sehen.

Die Nahstufe hat 59.900 Dreiecke. Davon entfallen 7.300 auf den Kopf, 2.460 auf Augen und Gesichtslinien, 11.750 auf den Körper und 38.390 auf die Ausrüstung. Die Arbeitsdatei ist 3.902.182 Byte groß und enthält alle 13 Materialbilder. Als einzelne PNG belegen sie zusammen 1.474.207 Byte. Die Größenangabe für den Spielimport folgt mit dem neuen FBX.

Die Haut bekommt erhabene Warzen aus der dichten Körperform. Für die Poren und Falten berechnet das Skript ein höher aufgelöstes Relief und mittelt dessen Normalen auf die Bildgröße. Die Scheitelfarbe steuert die Schattierung und die Feuchtigkeit in Vertiefungen. Messing, Kupfer und Stahl haben eigene Abrieb- und Oxidationsmuster. Glas und leuchtender Kern sitzen gemeinsam in der Gruppe `capsule` bei (−6, 38, 144). Das Gestell bleibt am Rücken. Die Gruppe `gear` enthält den Stab, `hose0` bis `hose15` den Schlauch.

Die Prüfung der Ruhepose misst beide Sohlen bei 0 cm. Bei den Ausrüstungsgruppen liegen Dreiecksschnitte am Schurzansatz, an der Metallfassung und an Schlauchverbindungen. Das Gestell schneidet weder Glas noch Kern. Zwischen Stab und Armschiene gibt es keinen Schnitt. Unter der Kleidung und am Griff schneiden sich Flächen von Körper und Ausrüstung. Feste Verbindungen innerhalb einer Gruppe erfasst die Prüfung nicht. Skelett, Bewegungen, weitere Detailstufen und die Kontrolle in Unreal stehen für diese Fassung aus.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/surface02.py -- /tmp/mire/Shepherd02 detail side
```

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
