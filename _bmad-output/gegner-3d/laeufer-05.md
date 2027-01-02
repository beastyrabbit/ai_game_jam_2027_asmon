# Läufer 05 · Platte über dem Auge

## Beobachtungen vor der letzten Formkorrektur

Die neue Fotovorgabe kam während der Studie. Vor dem letzten Umbau habe ich 29 Naturfotos aus sechs Gruppen angesehen. Die Bilder blieben außerhalb des Projekts. Die Quellen stehen im [Verzeichnis](ki-und-assets.md).

- Am Pfeilschwanzkrebs zieht sich ein schmaler Saum um eine ruhige, glänzende Kuppel. Das seitliche Auge liegt am Ende eines flach auslaufenden Kamms.
- Bei der Kokosnusskrabbe sitzen kurze helle Kerben in Gruppen am Rand der dunklen Schale. Das weichere Gewebe erscheint nur in den schmalen Gelenkspalten.
- Seepocken bilden ungleiche Inseln mit freien Stellen dazwischen. Die Ränder sind außen dick und hell, die Öffnungen tief und unregelmäßig.
- Auf dem Schildkrötenpanzer biegen Wachstumsringe mit der Plattenkontur ab. Sie stehen teils dicht zusammen. Auf den abgeriebenen Buckeln verschwinden sie fast ganz. Unter dem Überhang staut sich die Halshaut.
- Bei der Auster springt an einem Bruch jede Schicht anders weit zurück. Dünne helle Lippen stehen über dunklen Taschen. Die Innenseite ist erstaunlich glatt.
- Die Nashornhaut hat wenige tiefe Hauptfalten. Kleine Querfurchen unterteilen längliche Hautfelder. Sie ändern ihre Richtung an der großen Falte und laufen in der Mulde zusammen.

## Nur die Augenplatte und die Haut dahinter

[50 cm](laeufer-05-50cm.webp) · [20 cm](laeufer-05-20cm.webp) · [03 bis 05 in Farbe](laeufer-05-vergleich.webp) · [03 bis 05 in Grau](laeufer-05-grau.webp) · [Einzelprobe](laeufer-05-einzeln.webp)

Mein Urteil ist bei der Form eindeutig. In 03 verschwindet der Riss im Graubild, in 04 bleibt ein gezackter Einschnitt. In 05 sieht man auch die geschichtete Bruchwand, die dünne stehengebliebene Unterkante und die Hautfelder zwischen den Falten. Bei 20 cm wirkt die Schale noch stellenweise wie nasser Stein. Einige Stufen rechts sind zu gleichmäßig. Die glatten Augen und die übrigen Platten gehören zum alten Kopf.

Die Vergleiche zeigen links 03, mittig 04, rechts die Probe in der Umgebung von 04. Oben sind es 50 cm, unten 20 cm von der Kamera zum jeweiligen Zielpunkt. Pose, Brennweite und Licht sind je Reihe gleich. Im Graubild ersetzt ein einzelnes mattes Material alle Oberflächen des Tiers. Sämtliche Farb-, Rauheits- und Reliefkarten entfallen dort.

## Was in der Form steckt

- Aus den Tiefenprofilen von Schneckenschale und Stein entstehen große Wölbungen. Zur Kante hin liegen mehrere abgebrochene Wachstumsränder dicht beieinander. Die stärkste Kerbe folgt einem dieser Ränder. In der Bruchwand liegen kleinere Stufen mit Körnung aus Korallenkalk und Stein.
- Rund 10 cm, 2 cm und 3 mm sind gestalterische Größenordnungen für Wölbung, Wachstumsränder und Kleinstformen. Höhe und Maßstab wurden für das Tier verändert. Die Lederprofile auf der Schläfe folgen den breiten Falten und stauchen sich am Ansatz.
- Die Platte hat 5.683.200 Dreiecke, das Hautstück 1.657.440. Pigment und Rauheit liegen direkt an den Punkten. Zwei lineare 1024er Detailkarten für Kalk und Leder ergänzen die farbige Ansicht. Die Projektion über drei lokale Achsen umgeht die alte UV-Streckung an den Bruchwänden. Eine neue Spieltextur und die Verteilung der Bildpunkte auf Kopf und Rücken stehen aus.
- Die [Netzprüfung](../../art-source/enemies/check05.py) vergleicht alle zwölf gemeinsamen Kanten der sechs Plattenflächen punktweise. Sie stimmen exakt überein. Alle 7.340.640 Dreiecke haben positive Fläche. Die beiden Dreiecke jedes getesteten Vierecks bilden einen Winkel unter 90 Grad zwischen ihren Normalen.
- Bei der [Einzelprobe](../../art-source/enemies/isolate05.py) fand der Schnittprüfer in der festen Pose keine Überschneidung zwischen den sechs Plattenflächen und der Haut. Das ist keine Prüfung aller Selbstüberschneidungen. Der alte Kopf dient nur dem Bildvergleich. Dort schneiden die äußeren Bereiche des Hautstücks unter anderem Auge, Lid und Wange. Die Platte trifft Krone, Nasenplatte und den Ansatz des Kopffächers. Diese Anschlüsse müssen bei einer Übertragung neu geformt werden. Der Ausschnitt ist weder animiert noch für das Spiel exportiert.

## Nachbau

Die [zehn Eingabedateien](../../art-source/enemies/scans05.json) entsprechend den Schlüsseln in einem lokalen Arbeitsverzeichnis runner05 ablegen. Bei Leather037 nur das angegebene Archivmitglied verwenden. Die Skripte und ihre Hilfsprogramme liegen in art-source/enemies.

1. relief05.py mit dem Verzeichnis als erstem Argument prüft die Eingaben, projiziert die beiden Netze und schreibt die Flächen und Detailkarten. Die zusätzliche Option project erzwingt die Neuberechnung der beiden zwischengespeicherten Projektionen und endet danach. check05.py erhält dasselbe Verzeichnis.
2. Die bisherigen Arbeitsordner runner03 und runner04 liegen neben runner05. Sie enthalten die jeweiligen Blender-Dateien und Körperkarten, die Panzerkarten liegen jeweils unter 2048. Unter runner04/Runner04 liegt die Exportbeschreibung Runner04.json.
3. In Blender 5.3.1 erhält study05.py nach dem Argumenttrenner das Arbeitsverzeichnis runner05, die Version 03, 04 oder 05 und die Optionen color grey 50 20. Bei 05 schreibt save die lokale Vergleichsszene Shield05.blend. Mit dieser Szene erzeugt isolate05.py mit dem gleichen Arbeitsverzeichnis die separate Datei Sample05.blend und das Graubild der Einzelteile. Beide Arbeitsdateien bleiben lokal.
