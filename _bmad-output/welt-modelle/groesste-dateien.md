# Die 20 größten Dateien des Weltexports

Gemessen am Stand `db925102` auf jam/welt. Die ersten 20 von 474 Dateien belegen **53.122.584 von 133.513.632 Bytes** (39,79 %). Gezählt sind die tatsächlichen PNG-, FBX- und Begleitdateien unter [export/world](../../art-source/export/world), einschließlich grauer Testdaten. Blender-Dateien und Prüfbilder liegen außerhalb. Die Reihenfolge im gepackten Spiel kann erheblich abweichen.

**Zuerst in Unreal messen.** Für denselben Spielstand die Paketgröße je Inhalt, belegten Grafikspeicher, Startzeit und Bildzeiten auf dem Zielrechner festhalten. Zuerst ungenutzte Testdaten und doppelte Importe prüfen. Erst bei Bedarf je einen Vorschlag testen und erneut packen. Keine Änderung übernehmen, die bei gleicher Kamera und Beleuchtung sichtbar ist, die Ladezeit spürbar verlängert oder bei der Fahrt und im Kampf Ruckler verursacht. Bei 60 Bildern pro Sekunde bleiben rund 16,7 ms pro Bild. Diese Liste enthält keine Umbauten und keine vorausgesetzte Ersparnis.

| Rang | Datei ab export/world | Bytes | Möglicher Versuch nach der Messung | Sichtprüfung |
| ---: | --- | ---: | --- | --- |
| 1 | `beschlaege/Panel_C.png` | 7.612.639 | Schrift und Farbkanten als Masken in Originalauflösung erhalten. Grundblech, Rost und Schmutz aus gemeinsamem Material beziehen. | Schablonenkanten und Wasserläufe im seitlichen Licht. |
| 2 | `beschlaege/Panel_N.png` | 7.088.062 | Prüfen, ob Unreal bereits BC5 nutzt. Sonst zwei Richtungskanäle speichern und die dritte Komponente wie bei normalen BC5-Karten ergänzen. | Flache Dellen und Rostnarben aus schräger Sicht, ohne umgekehrte Höhen. |
| 3 | `descent/Wear.png` | 3.976.457 | Helligkeit, Schmutz und Rauheit speichern. Die drei Farbfaktoren wie in wear.py aus den ersten beiden Werten ableiten. Prüfen, ob der Wegfall des Alphakanals das Paket verkleinert. | Stiefelprofile, Schleifspuren und matte Laufspur durch das Quartier. |
| 4 | `fotos/C_Email.png` | 2.561.640 | Die gemeinsame Helligkeit und Rostmaske der drei Metalloberflächen wiederverwenden. Den hellen Grundton und die Stärke der Abplatzer als Werte setzen. | Helle Schicht und dunkle Fehlstellen an den Kanten. |
| 5 | `landing/SM_Landing_Schutzwand07.fbx` | 2.516.812 | Leuchte mit Sockel und Leitungen separat auf den gemeinsamen Wandkörper setzen. Beim Import die Teile einmal anlegen. | Höhe der Leuchte, Lichtpunkt, Kabel und Umriss von Feld 07. |
| 6 | `fotos/H_Stahl.png` | 2.376.290 | Die identische Höhe für Stahl, Email und Lack einmal speichern. Die Metallmaske ausschließlich für Stahl behalten. | Blankes Metall neben stumpfem Rost und unveränderte Reliefhöhe. |
| 7 | `beschlaege/Tread_N.png` | 2.182.543 | Ein kleines, nahtlos wiederholtes Rautenprofil mit derselben Ausrichtung pro Feld nutzen. Die unregelmäßigen Kratzer separat erhalten. | Wandernde Glanzkanten und Flimmern in der Bewegung. |
| 8 | `fotos/C_Stoff.png` | 2.164.642 | Gewebe und Schmutz als zwei Graustufen speichern und mit den vorhandenen Garn- und Erdtonwerten mischen. | Webrichtung, Flicken und Farbübergänge am Zelt. |
| 9 | `landing/SM_Landing_Schutzwand.fbx` | 2.084.844 | Die Grundkonstruktion von Feld 08 für alle drei Felder verwenden. Nummer, Verschraubung und Reparaturblech getrennt setzen. | Feld 08 von hinten und vorn, gleiche Deckung und keine sichtbaren Fugen. |
| 10 | `landing/SM_Landing_Schutzwand09.fbx` | 2.073.388 | Nur das abweichend gedrehte Reparaturstück, die Schweißspuren und die Nummer 09 als Variante vorhalten. | Winkel und Größe des Flickens, Schraubenköpfe und Fernansicht. |
| 11 | `fotos/H_Stoff.png` | 2.062.398 | Blau ist durchgehend null. Höhe und Rauheit in zwei linearen Kanälen führen und die Metallstärke fest auf null setzen. | Stoff bleibt auf der Schattenseite matt, die Faserhöhe bleibt erhalten. |
| 12 | `fotos/H_Email.png` | 1.877.628 | Nach Auslagerung der gemeinsamen Höhe nur die Rauheit für Email speichern. Blau ist null. | Kein zusätzlicher Glanz auf hellen Flächen. |
| 13 | `fotos/H_Lack.png` | 1.873.975 | Die eigene Rauheit in einen freien Kanal neben der Emailrauheit legen. Dieselbe Höhe wie Stahl verwenden und Metallstärke null setzen. | Rostläufe unter dem Lack im Gegenlicht. |
| 14 | `fotos/C_Lack.png` | 1.869.550 | Den roten Grundton aus der gemeinsamen Helligkeit erzeugen. Die andere Deckkraft der Rostmaske aus photos.py beibehalten. | Rost und Rot müssen auch bei warmem Werkstattlicht unterscheidbar bleiben. |
| 15 | `fotos/C_Erde.png` | 1.854.724 | Die eine Helligkeitskarte aus photos.py und drei Farbwerte nutzen. Die Farbraumumrechnung beim Mischen beibehalten. | Feiner Farbverlauf vom trockenen zum dunklen Boden. |
| 16 | `fotos/C_Stahl.png` | 1.852.373 | Gemeinsame Blechhelligkeit und Rostfarbe mit dem eigenen Anteil freiliegenden Stahls kombinieren. Die Ölspuren getrennt erhalten. | Farbneutralität und Rostgrenzen an den Streben. |
| 17 | `beschlaege/Tread_C.png` | 1.797.848 | Den Grundlack mit dem glatten Deckblech teilen. Abgeriebene Rauten, Ränder und Schmutz über eine Maske auftragen. | Rutschblech neben glatter Platte und stumpfen Randrinnen. |
| 18 | `landing/SM_Landing_Kapsel.fbx` | 1.791.868 | Identische Mantelsegmente und wiederkehrende Verstärkungen einmal speichern und beim Einbau drehen. Den Einstieg separat lassen. | Drei Meter breite Öffnung, Schatten an den Stößen und Blick von innen. |
| 19 | `beschlaege/Hatch_C.png` | 1.765.131 | Grundstahl aus dem Deck übernehmen. Für die Luke nur Dichtungsrand, Rost und Werkzeugspuren als Masken vorhalten. | Bögen an den unteren Schrauben und Tropfspuren. |
| 20 | `cult/SM_Cult_Plane.fbx` | 1.739.772 | Wiederholte Pfosten, Füße und Schellen gemeinsam verwenden. Das gefaltete Tuch mit seiner Kontur beibehalten. | Durchhang, Flicken und Eckpunkte aus der Nähe und beim Wechsel der Detailstufe. |

## Was sich bereits belegen lässt

- Der rote Höhenkanal in H_Stahl, H_Email und H_Lack ist Pixel für Pixel identisch. Bei H_Email, H_Lack und H_Stoff ist der blaue Kanal überall null. Geprüft mit Pillow an den 1024 × 1024 Bildpunkten. Die Rauheit bleibt je Material eigenständig. Ein leerer Kanal allein spart bei Blockkompression unter Umständen nichts.
- [Metall, Stoff und Erde](../../art-source/world/photos.py), [Deck und Luke](../../art-source/world/reference/surfaces.py) und [Laufspuren](../../art-source/world/reference/wear.py) enthalten die ursprünglichen Mischungen. Die Vorschläge zu denselben Karten gehören zusammen. Zusätzliche Abfragen im Material müssen mitgemessen werden.
- [Wände](../../art-source/world/reference/forge.py), [Kapsel](../../art-source/world/landing.py) und [Plane](../../art-source/world/metal.py) enthalten wiederkehrende Bauteile. Bei einer Aufteilung müssen die Kollisionsformen gleich bleiben. Die Zahl der Zeichenaufrufe und die Zeiten beim ersten Auftauchen der Teile mitprüfen.

## Versuch mit vier Steuerkarten · für später zurückgestellt

**Das Format bleibt für den ersten gemeinsamen Bau unverändert.** Eine Probe außerhalb des Projekts mit Pillow ergab eine mögliche Ersparnis von **2.690.102 Bytes im Rohbestand**. H_Stahl bliebe unverändert bei 2.376.290 Bytes. H_Stoff, H_Email und H_Lack belegen zusammen 5.814.001 Bytes. Eine einzige RGBA-Datei mit den unten aufgeführten Kanälen belegte 3.122.249 Bytes bei PNG-Kompressionsstufe 7. Von der Differenz von 2.691.752 Bytes gehen im Versuch 1.650 Bytes für 39 Materialeinträge in sieben Listen ab.

| Lineare Steuerkarte | Rot | Grün | Blau | Alpha |
| --- | --- | --- | --- | --- |
| H_Stahl.png | Gemeinsame Höhe für Stahl, Email und Lack | Rauheit Stahl | Metallanteil Stahl | entfällt |
| H_Stoff.png | Höhe Stoff | Rauheit Stoff | Rauheit Email | Rauheit Lack |

Der Vorschlag lässt `control` auf die Karte mit der Rauheit zeigen. `roughnessChannel` ist standardmäßig `G`, für Email wäre es `B`, für Lack `A`. `heightControl` verweist bei beiden auf `../fotos/H_Stahl.png`, sonst gilt `control`. Der Import müsste diesen relativen Pfad wie `control` auflösen und die aus dieser Karte berechnete Normalenkarte verwenden. Stoff, Email und Lack setzen `metallic` fest auf null. Alpha enthält Daten und muss unabhängig von RGB gelesen werden. H_Email und H_Lack würden erst nach gemeinsamer Umstellung von Generator, Blender-Szenen, Materiallisten und Import entfallen.

In der Probe ließen sich alle drei ursprünglichen RGB-Bilder aus den beiden Karten und dem konstanten Nullwert ohne eine einzige Pixelabweichung wiederherstellen. Das belegt nur die Rohdaten. Die Blockkompression in Unreal kann unabhängige Kanäle gemeinsam verfälschen und zusätzliche Flecken erzeugen. Erst den bisherigen Bau messen. Falls der Platz gebraucht wird, dieselben Kameras, Beleuchtung und Detailstufen im gepackten Spiel vergleichen, besonders Email und Lack im Streiflicht. Auch die tatsächliche Paketgröße einschließlich der erzeugten Normalenkarten prüfen.
