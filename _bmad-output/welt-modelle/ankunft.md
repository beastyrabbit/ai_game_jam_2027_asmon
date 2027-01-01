# Soft Landing · Aus der Kapsel

| Kapsel und abgeworfene Luke | Erster Blick durch den Innenring |
| --- | --- |
| ![Kapsel](pruefbilder/nah-kapsel.webp) | ![Ausstieg](pruefbilder/hoch-luke.webp) |
| **Startpunkt** | **Zufahrt** |
| ![Deck](pruefbilder/hoch-deck.webp) | ![Straße](pruefbilder/hoch-zufahrt.webp) |

| Hitzeschild und gerissene Leitungen | Verlassene Deckkante |
| --- | --- |
| ![Einschlag](pruefbilder/nah-einschlag.webp) | ![Unkraut](pruefbilder/hoch-wildwuchs.webp) |

## Einschlag und Alter

Die [Einschlagteile](../../art-source/world/impact.py) neigen die obere Hülle um knapp sieben Grad. Die Luke, die Halter und der Innenboden bleiben gerade. 12 eingedrückte Deckfelder, 8 teilweise offene Gitter am Rand, 6 Flicken und 154 normale Felder ergeben die ursprünglichen 180 Felder. Die beschädigten Stellen haben dieselbe begehbare Fläche. `effects` enthält je sieben Positionen für Dampf und Ruß am Schild mit Blickrichtung nach außen. Der Dampf beginnt beim Aufschlag, der Ruß bleibt. Die Bilder zeigen die Brandspuren am Metall ohne Partikeleffekte.

Zwischen den Platten wachsen Kriecher. Laub, Ranken, umgefallene Fässer, eine Lampe und zwei umgestürzte Schubkarren liegen an den Seiten. Von 38 Bäumen tragen neun goldene Schirme. Die übrigen sind Hohlstämme, Schleierbäume, Windtreppen und Netzbögen. Die Blickrichtungen aus der ersten Fassung wurden beibehalten.

## Aufbau

Die [Liste](../../art-source/export/world/landing/szene.json) wird einmal in Weltkoordinaten geladen. Sie enthält das 72 × 40 m große Deck auf +8 m, die Kapsel, die 102 m lange Rampe zum Nordtor sowie den Vorplatz, die beiden Spitzen und die erste Halle als Blickziel. Von der offenen Luke aus steht die geteilte Spitze genau zwischen den beiden Reihen der Bodenlichter. Das Deck bleibt eben. Keine Einschlagmulde und kein Wrack. Die Unterstände stehen wie in den grauen Räumen weit seitlich. Die erste Probe zeigt das Ziel vor dem Einbau der Außenmauer, ohne Figuren, Angriff, Waffen und Fernlandschaft.

- `instances` in Unreal-Zentimetern, Y gespiegelt, Winkel in Grad. Falls vorhanden, `scale` lokal vor der Drehung anwenden. `zone` ordnet das Bild den bestehenden Räumen zu. Bei `hidden` anfangs ausblenden. Änderungen über `switch`, sonst den Zonennamen, steuern. Die Ansichtsschalter in `views` gelten nur für die Prüfbilder.
- Die Spielkollisionen der grauen Räume bleiben erhalten. Ihre sichtbaren Ersatzklötze ausblenden. Ausnahme unter `replaceCollision` ist der massive Platzhalter aussen_kapsel. Ihn durch die Hüllen der mit `useUCX` markierten Teile ersetzen. Alle übrigen Bilder ohne zusätzliche Kollision. Die Straße fällt über 17 Felder von +8 auf 0 m, beide Rinnen liegen außerhalb ihrer 8 m Breite.
- Kapselhülle Ø 9 m, 10 m hoch, drei leere Waffenhalter und ein Weihrauchgefäß. Die 3 × 3 m große Luke hat ihren Ursprung unten in der Mitte. Vor dem Aufschlag den ersten Eintrag aus `hatch.keys` setzen. Beim Aufschlag die 39 Zeitpunkte in Sekunden mit Position und Rollwinkel interpolieren. Sie lösen die Luke aus der Fassung, kippen sie nach Süden und lassen sie einmal nachfedern. Die Liste der Teile zeigt die Endlage. Erst danach die liegende Kollision aktivieren. Der Spielerstart bleibt bei [−3800, −21200, 800].
- Die Liste nutzt die vorhandenen Pakete Cult, Hochkultur, Quartier, Brut und die Pflanzenbibliothek 3cf786c. Ganze Pflanzen über ihren Namen in `plants.json` auflösen, einzelne SM_P-Teile direkt laden. Die sechs Schirmbaum- und Staudenvarianten können auch als vollständige Modelle geladen werden. Die Pflanzenbilder nutzen T_Wetland.png. Identische Formen gemeinsam zeichnen.
- `assemblies` verweist auf den [Räumer](raeumer.md) und die acht Platzierungen des Baumsturzes. Ihre eigenen lokalen Positionen am jeweiligen Marker drehen und versetzen. Die Vorschau lässt beide beweglichen Gruppen aus. Der Räumer steht auf (−55, 113) und zeigt nach Westen. Der Stamm liegt bei (−64, 113) quer dazu. Die Straße bleibt auch bei 6 m Abstand beiderseits ihrer Mitte frei. Die Uhrfeder liegt im offenen Werkzeugkasten neben dem Ölkännchen am bestehenden Marker.
- Die Bodenfeuchte, das Streulicht und der Wolkenhimmel dienen der Probe. Die hellen Masten stehen auf dem Deck, die Uhr ist noch dunkel. Die Sonne in `sun` einmal für die gesamte Szene verwenden.

## Prüfung und Kosten

[27 eigene FBX mit je drei Stufen](messwerte-landing.json) belegen 3.711.012 Bytes. Die [Aufstellung](szene-landing.json) zählt 1.540 Teile mit den Pflanzen. Bei den vier dunkleren Baumarten, Stauden, Rosetten und Blasenbüschen setzt `minLOD` die erste verwendete Stufe auf 1. Diese Obergrenze gilt auch für die aus Einzelteilen zusammengesetzten Pflanzen. So bleiben im teuersten Fall 4.016.244 Dreiecke. Ohne die Begrenzung wären es 13.418.786. Mit den vorgeschlagenen Entfernungen aus `lodDistanceCm` sind es aus der Luke rechnerisch 424.520 vor dem Ausblenden verdeckter Teile. Die Zahl schließt andere Abschnitte und die zwei beweglichen A1-Gruppen aus. [budget.py](../../art-source/world/budget.py) schätzt für alle bisherigen Weltpakete ohne Pflanzen 34,7 bis 70,5 MB. Ziel höchstens 90 MB. Bildrate und gepackte Größe sind erst in Unreal messbar.

In Blender geprüft wurden der Weg aus dem Innenring, der Zugang zum Vorplatz, die Querung zwischen den A1-Markern, die Ränder der Fahrbahn und die Bodenfreiheit der Luke in allen 39 Stellungen. Sichtstrahlen gegen die sichtbaren Modelle prüfen beide Spitzen und den Eingang aus Luke und Startposition sowie die spätere Uhrposition vom Start aus.

[Generator](../../art-source/world/journey.py) und [Bauteile](../../art-source/world/landing.py) mit run.sh starten. `journey.py landing export` schreibt den Baukasten mit geprüften FBX. Die Datei teile.json ordnet nur die Einzelteile zur Inspektion an. `journey.py landing preview Ausgabeordner 14 -` baut die eigentliche Liste szene.json und die Bilder. Mit 0 statt 14 nur prüfen und Listen schreiben. Bei getrennter Pflanzenbibliothek das Minus durch den Ordner mit Pflanzen.blend, T_Wetland.png, models.json und species.json ersetzen. Letztere sind die Messwerte aus dem Pflanzenbericht. Einzelne Bildnamen können folgen.


Die westliche Bank hat eine runde Öffnung von 2,20 m Radius für die Grube aus jam/pflanzen 3cf786c. Für dieses Teil aus der Baumgruppe gilt einmalig die Weltposition aus `a1Fixed` mit Rollwinkel entlang der Steigung. Den Teller mit dem Stamm schieben. Die graue Lauffläche bleibt geschlossen. Geprüft sind die offene Mitte und der geschlossene Rand in 180 Richtungen einschließlich Rinne, Ufer und Wasser. Eine der beiden Spitzen ist oben ausgebrochen. Die übrigen Altersspuren am Eingang kommen mit [Post Relief](aussen.md).
