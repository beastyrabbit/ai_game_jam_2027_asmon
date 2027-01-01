# Cult · Teile der Stellung

![Baukasten auf dem Prüfboden](pruefbilder/cult.webp)

[Blender-Szene](../../art-source/world/cult.blend) und [Exporte](../../art-source/export/world/cult/). Neu bauen mit `art-source/world/run.sh build_props.py cult /gewünschte/Ausgabe.png`. Die Positionen in `teile.json` zeigen die Teile auf dem Prüfboden. Maßstab und Achsen entsprechen dem [Hof](hochkultur.md).

- Eine 2 m breite schräge Panzerplatte bekommt zwei Gelenkfüße. Die lokale X-Achse zeigt zur Bedrohung. Die Füße greifen nach hinten. Gerüstfeld 4 × 4 m, Dachplane 4 × 5 m mit Flicken, gespannten Kanten und 3 m langen Pfosten. Den Ursprung der Plane auf +3 m setzen.
- Das Zifferblatt hat 7 m Durchmesser. Beide Zeiger drehen einzeln um den Mittelpunkt. Sie liegen 28 und 38 cm vor der Scheibe. Die Uhrzeit steuert das Spiel. Der graue Turm enthält noch Platzhalter für die vier Uhren.
- Das Horn öffnet sich in lokaler X-Richtung. Der Geschützsockel hat sechs Ausleger auf knapp 6 m Durchmesser. Die freie Aufnahme liegt mittig bei +1,22 m. Die Waffe kommt separat. Am Schrein bleibt die helle Zeichenplatte leer.
- Die Kerzen sind aus. Kiste und Energieblock verwenden denselben Rahmen. Kabel bleiben am Rand. Die flachen Stecker haben eigene Kollision. Der Kartentisch misst knapp 5 m und passt mit Bänken unter die Spitze der Maschine.

## Nahaufnahmen der zweiten Fassung

| Teil | Dreiecke nah | Was sich gegenüber der ersten Fassung geändert hat |
| --- | ---: | --- |
| [Uhr mit Zeigern](pruefbilder/nah-zifferblatt.webp) | 33.598 | Stahlsegmente, erhabene Ziffern, verschraubte Laschen, Gegengewichte und abgeriebene Zeiger |
| [Plane](pruefbilder/nah-plane.webp) | 64.616 | Durchhang, ungleiche Stoffbahnen, Ösen, Zugfalten, genähte Flicken und Seilwicklungen |
| [Kiste](pruefbilder/nah-kiste.webp) | 15.952 | Ausgebrochene Blechkanten, Beschläge, Schweißnaht, Schließen und klappbare Griffe in Ruhestellung |
| [Geschützsockel](pruefbilder/nah-geschuetzsockel.webp) | 56.682 | Sechs hydraulische Stützen mit Lagerbolzen, Leitungen, Schweißnähten und verschraubten Füßen |

Die Nahaufnahmen entstehen mit `run.sh closeups.py Ausgabeordner 1440 24`. Die Kamera zeigt die höchste Detailstufe unter seitlichem Licht. Die [Hofvorlage](../concept-art-welt/10-dichter-hof.webp) gibt Kisten und Stoffe direkt vor. Bei Uhr und Sockel sind Form, Beschläge und Aufteilung eigene Entwürfe im selben Materialstil. Die Plane ist fest modelliert. Beweglich im Spiel sind die getrennten Uhrzeiger. Die restlichen Teile haben die neue Oberfläche und überarbeitete Kanten, aber weniger Kleinteile.

## Materialien und Platzbedarf

[material.json](../../art-source/export/world/cult/material.json) ordnet jedem Material zwei [Fototexturen](../../art-source/export/world/fotos/) zu. `base` als sRGB lesen und linear mit `tintLinear` multiplizieren. `control` ohne sRGB lesen. Rot ist die Reliefhöhe, Grün die Rauheit und Blau der Metallanteil. Feste Werte in der Liste haben Vorrang. UVs mit `4 / repeatM` multiplizieren. `bumpM` ist die Reliefdistanz in Metern, `bumpStrength` die Stärke. Die alten sechs T-Dateien für Cult entfallen. Die Materialnamen bleiben für bestehende Zuweisungen erhalten, etwa M_Papier für cremefarbenen Lack. [Quellen und Rechte](ki-und-assets.md).

[Messung](messwerte-cult.json) für je ein Exemplar. 16 Modelle mit 214.132, 85.296 und 12.916 Dreiecken, 7.837.856 Bytes FBX. Die acht von Cult benötigten 1K-Dateien belegen 16.689.565 Bytes, alle zwölf gemeinsam genutzten Fototexturen 22.433.796 Bytes. Alle FBX zurückgelesen, Szene neu geöffnet und Bildpfade geprüft. Import, Zuordnung der Materialien, Bedienung und Bildrate in Unreal sind offen.
