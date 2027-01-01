# Größenprüfung des Kernwalds vor dem Ausbau der Zufahrt

Referenzstand f7165081. Die [aktuellen Exportwerte](einbau-kernwald.md) enthalten zusätzlich die Militärstraßen und die schmalen Pfade.

Der Installer erzeugt 211 FBX- und Bilddateien mit 98.665.192 Byte. Die 20 größten belegen 48.460.237 Byte. Gemessen wurden die Eingabedateien in staging vor dem Unreal-Import. Manifest, Platzierungsdaten und Prüfberichte sind separat. Für das Ziel von 60 MB zählt der gepackte Cook. Die Vorschläge sind ungeprüft und noch nicht umgesetzt.

## Wege zuerst

Die 29 Wegteile belegen zusammen 23.211.052 Byte. Die größte Einzeldatei ist SM_Weg_Lehm_1_42.fbx mit 1.211.820 Byte. Die Höhen und Kurven sind ortsabhängig. Als Erstes die wiederkehrenden Bohlen, Stifte und Platten von der individuellen Trasse trennen und über lokale Transformationen wiederverwenden. Bruchkanten, Fugen und Spurprofile für die Nahaufnahme erhalten. Die möglichen zusätzlichen Instanzen vor einer Umstellung gegen die Grenze von 78.000 prüfen.

## Einzeldateien nach Rohgröße

Bei Modellen stehen die Dreieckszahlen in der Reihenfolge von nah bis fern. Bei Karten steht die Auflösung in Pixeln. Gleiche Dreieckszahlen belegen keine geometrische Übereinstimmung.

| Datei | Byte | Geometrie oder Karte | Zu prüfende Maßnahme |
|---|---:|---|---|
| `T_Wetland.png` | 6.232.870 | 2048 × 2048 RGBA | Alpha enthält Daten. Nur bei reiner RGB-Nutzung im finalen Material den vierten Kanal beim Cook auslassen. |
| `T_Bueschel.png` | 4.323.624 | 2048 × 2048 RGBA | Leere Ränder je Blattgruppe enger packen. Deckung der Alphamaske in allen Mips vergleichen. |
| `T_Aufsitzer.png` | 2.976.911 | 1152 × 1152 RGBA | Farbkarte mit den belegten Aufsitzer-UVs abgleichen und ungenutzte Kacheln entfernen. Randpixel gegen Ausbluten belassen. |
| `SM_Totholz.fbx` | 2.808.924 | 53.599 / 22.091 / 7.041 / 1.894 | Die 104 Kollisionskörper auf deckungsgleiche oder vollständig eingeschlossene Hüllen prüfen. Begehbarkeit und Treffer testen. |
| `SM_Hohl_Stamm.fbx` | 2.716.028 | 46.067 / 11.381 / 3.256 / 698 | Bei den 81 Kollisionskörpern gemeinsame Formen der Stammvarianten prüfen und nur identische Daten teilen. |
| `T_Hain.png` | 2.663.253 | 1920 × 1920 RGBA | Fernatlas nach maximaler projizierter Kronengröße prüfen. Die höchste Mip-Stufe nur bei nachweislich fehlenden Abrufen weglassen. |
| `SM_Hohl_Stamm_B.fbx` | 2.641.932 | 46.067 / 11.381 / 3.256 / 698 | Basisstamm mit lokaler Verformung für B testen. Eine Spiegelung allein nur bei deckungsgleichen Astansätzen und Kollisionen nutzen. |
| `SM_Fleck_Schlingenbusch.fbx` | 2.569.292 | 75.784 / 11.586 / 3.584 | Wiederholte Schlingen als gemeinsames Teil mit lokalen Drehungen prüfen. Zusätzliche Instanzen gegen die Obergrenze rechnen. |
| `SM_Schirm_Stamm.fbx` | 2.311.900 | 40.683 / 10.502 / 3.117 / 695 | Im zweiten Fernmodell verdeckte Innenflächen des Stammfußes suchen. Außenkontur und Wurzelanschlüsse erhalten. |
| `SM_Schirm_Stamm_B.fbx` | 2.277.084 | 40.683 / 10.502 / 3.117 / 695 | Abweichungen zum Schirmstamm pro Stufe messen. Nur deckungsgleiche Fernstufen durch gedrehte Instanzen ersetzen. |
| `SM_Wald_Krone1.fbx` | 2.063.084 | 37.876 / 17.836 / 5.172 / 168 | Die 168 Dreiecke der Fernkrone mit Krone0 vergleichen und bei identischer Silhouette dieselbe gedrehte Form verwenden. |
| `SM_Wald_Krone0.fbx` | 2.053.868 | 37.876 / 17.836 / 5.172 / 168 | Mehrfach vorkommende Blattfächer in der zweiten Stufe erkennen und gleiche Geometrie teilen. Schattenriss gegen Krone1 prüfen. |
| `SM_Fleck_Blasenbusch.fbx` | 1.818.524 | 59.712 / 12.136 / 2.772 | Gleiche Blasen mit unterschiedlicher Skalierung als ein Grundmodell testen. Kontaktschatten und Instanzzahl prüfen. |
| `SM_Netzbogen_Stamm.fbx` | 1.679.116 | 29.271 / 7.120 / 2.024 / 468 | Für die Fernstufen innenliegende Netzstreben entfernen, sofern sie aus keinem Kamerawinkel sichtbar sind. |
| `SM_Fleck_Rostkonsole.fbx` | 1.673.612 | 53.272 / 9.516 / 1.496 | Gleiche Konsolen in lokalen Koordinaten vergleichen und über Drehungen wiederverwenden. Farbvariation pro Instanz behalten. |
| `SM_Netzbogen_Stamm_B.fbx` | 1.648.908 | 29.271 / 7.120 / 2.024 / 468 | Gemeinsame Bogenabschnitte der Varianten einzeln abgleichen. Nur passende Abschnitte spiegeln und Normalen prüfen. |
| `T_Borke.png` | 1.579.043 | 1024 × 1024 RGB | Die Kanalbelegung mit dem finalen Rindenmaterial vergleichen. Bei ungenutzten Kanälen verbleibende Maske in freie Kanäle einer linearen Karte legen. |
| `T_Rinde_NormalDX.png` | 1.550.912 | 1024 × 1024 RGB | Zweikanalige BC5-Normalkompression prüfen. Blau aus XY rekonstruieren, DirectX-Grünrichtung und Streiflicht vergleichen. |
| `SM_Fleck_Funkenmoos.fbx` | 1.497.132 | 38.228 / 5.290 / 1.584 | Wiederholte Sporenköpfe als gemeinsame Form mit lokaler Skalierung prüfen und die Wirkung bei Gegenlicht vergleichen. |
| `SM_Schleierbaum_Stamm.fbx` | 1.374.220 | 22.803 / 5.569 / 1.609 / 393 | Beim fernen Stamm innenliegende Dreiecke an den Astgabeln entfernen. Die 45 Kollisionskörper separat auf Überdeckung prüfen. |
