# Ausbau der Weltmodelle

Die Vergleichsbilder zeigen links die matte Fassung aus 4d97a50 und rechts die neue Konstruktion. Alle Kameras bleiben pro Paar gleich. Bei der Übertragung liest Blender jedes FBX zurück und prüft die drei Detailstufen, UV-Koordinaten, Normalen, Einheiten und alle Punkte der bisherigen Kollisionshüllen. Größen in Bytes für die jeweils bearbeiteten FBX. Die gepackten Größen sind Schätzungen für die gesamte Welt ohne Pflanzen.

## Quartier

[Esstisch und Gang](pruefbilder/hoch-esstisch.webp) · [Betten und Spinde](pruefbilder/hoch-betten.webp)

24 FBX mit 3.583.408 Bytes. Der Tisch hat 20.448 / 6.768 / 1.416 Dreiecke und belegt 653.772 Bytes. Die Bänke haben 3.104 / 760 / 140 Dreiecke. Das Tischgestell hält fünf verschraubte Bohlen. Die sechs Plätze haben tiefe Teller mit abgesetztem Rand, offene Becher mit Henkeln, Stoffservietten und Löffel. Die Decken fallen über die Bettkante. Kissen, Matratzen und Vorhänge haben eigene Säume. Die Halter und Lüftungsschlitze an den Spinden sind modelliert. Das Bodenmaterial liegt nur auf den 24 ausgewählten Feldern. Die bisherigen Möbelpositionen bleiben erhalten. Gesamtstand 42,2–81,4 MB einschließlich der gemeinsamen Materialien.

### Zweiter Durchgang

[Tisch und Wäsche](pruefbilder/hoch-stoff-neu.webp) · [Vorhänge und Betten](pruefbilder/hoch-tuch-neu.webp)

Links steht hier die erste Überarbeitung 720320e. Die fünf neuen FBX haben zusammen 2.100.172 Bytes. Der Tisch hat jetzt 23.072 / 6.540 / 1.416 Dreiecke bei 729.148 Bytes. Die Henkel laufen rund aus. Kleine Schadstellen am Geschirr, Krümel und Standringe verteilen sich ungleichmäßig. Die Tücher hängen an Schlaufen, die Form zwischen den Aufhängungen und am Saum wird berechnet. Decken haben Mulden und einen Umschlag. Alle fünf bisherigen Hüllen sind unverändert. Gesamtstand 42,6–82,2 MB.

## Landedeck und Nordtor

[Landedeck und Wand](pruefbilder/hoch-landung-neu.webp) · [Nordtor und Zeichen](pruefbilder/hoch-nordtor-neu.webp)

55 FBX mit 16.198.868 Bytes. Die 43 gemeinsam genutzten Karten unter `beschlaege` belegen 28.831.933 Bytes. Gesamtstand 70,3–127,8 MB. Der Deckvergleich zeigt die tatsächlichen Positionen beim Start und lädt die neuen Beschläge aus den FBX. Die große Wand behält Farbe und Relief in 2048². Kleinere Beschläge, Geländer und Steuerkarten verwenden weniger Bildpunkte. Das Nordtor trägt genietete Emailleeinlagen. Die Zahlen 07 und 09 ersetzen zwei bisher gleiche Wandfelder an ihren alten Positionen. 08 behält den bisherigen Dateinamen. Die neuen Aufsätze, Sockel, Leuchten und fünf Geröllgruppen haben keine eigene Spielkollision. Die Wege vom Start und die drei Angriffsrouten am Tor wurden erneut geprüft.

Die Spielmodelle stammen aus den Python-Skripten und den ausgelieferten FBX. Ältere Blender-Dateien zeigen frühere Entwürfe. Keinen kompletten Baukasten mit dem alten Einzelexport über diese Lieferung schreiben.
