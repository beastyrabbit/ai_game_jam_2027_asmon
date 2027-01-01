# Rüstungen zum Wechseln

Stand 2027-01-01. Kennzeichnung wie im [Game-Design](game-design.md). Ausarbeitung: [Main], vom User änderbar.

## Vorgaben des Users

- Es gibt einen grundlegenden Körper. Rüstungsteile werden einzeln darübergezogen und lassen sich austauschen, zum Beispiel nur die Schuhe.
- **Zwölf Designs, jedes in Leicht, Mittel und Schwer**, alle in der Demo verfügbar. Das sind 36 Rüstungen und 180 Teile. Die drei Gewichte eines Designs teilen das Thema, haben aber jeweils eigene Formen und sind keine größeren oder kleineren Kopien.
- **Alles ist frei mischbar**, über Designs und Gewichte hinweg. Beispiel des Users: Handschuhe von Glutwerk, leichte Brust von Erbstück, schwerer Helm von Erbstück.
- Jede Figur hat menschliche Füße in Schuhen oder Stiefeln. Keine Räder oder Ketten, 05 Schwer ist im Bild schon geändert.
- Vorläufig bestätigte Entwürfe: [Designs 1 bis 6](../concept-art-figuren/varianten/vergleich-v3-1.webp), [Designs 7 bis 12](../concept-art-figuren/varianten/vergleich-v2-2.webp).
- Glutwerk (11) und Gezeitenkrone (12) sind die auffälligsten, angelehnt an Classic WoW.
- In Helm, Brust, Handschuhe, Beine und Stiefel kann man kleine, passende Effekte einbauen, zum Beispiel Nachtsicht in den Helm oder Sprungfedern gegen Fallschaden in die Stiefel. Einmal eingebaut, lassen sie sich nicht mehr entfernen.
- Jedes Teil lässt sich einzeln groß in 3D ansehen und drehen.
- Neben den Rüstungsteilen gibt es Plätze für Abzeichen, Erkennungsmarken und Geräte wie ein Nachtsichtgerät. Die genaue Zahl klärt der Thread Interface-Design.

## Aufbau der Figur

| Schicht | Was | Hinweis |
| --- | --- | --- |
| Grundkörper | Körper im dunklen Unteranzug, Kopf mit Gesicht, Hände | Ein Skelett für alle. Zu sehen, wo keine Rüstung sitzt |
| Helm | Kopf und Visier | Abnehmbar, darunter ein richtiges Gesicht |
| Brust | Oberkörper, Schultern, Oberarme | Trägt den Rücken mit der Lebensanzeige |
| Handschuhe | Unterarme und Hände | Finger müssen jede Waffe greifen können |
| Beine | Hüfte, Oberschenkel, Knie | |
| Stiefel | Unterschenkel und Füße | |
| Anbauteile | Erkennungsmarken, Abzeichen, Nachtsichtgerät, Taschen, Holster | An festen Ansatzpunkten, unabhängig vom Set |

## Regeln, damit alles zusammenpasst

- **Jedes Teil passt zu jedem anderen Set.** Feste Übergänge an Hals, Handgelenk, Taille und unter dem Knie: gleiche Lage, gleicher Umfang, der Unteranzug reicht darunter weiter.
- Alle Teile nutzen dasselbe Skelett und dieselben Bewegungen.
- Jedes Teil nennt, welche Bereiche des Grundkörpers es verdeckt. Diese werden ausgeblendet, damit nichts durchschaut.
- Große Schultern, Kragen und Platten dürfen beim Zielen, Ausweichen, Hocken und Liegen nicht durch Kopf, Arme oder Waffe gehen.
- Sehr große Schultern und Helme dürfen dem Spieler beim Zielen nicht die Sicht nehmen. Kamera und Durchsichtigkeit werden mit Set 11 und 12 geprüft.
- Die Lebensanzeige auf dem Rücken sitzt bei jedem Set an derselben Stelle.
- Leicht, mittel und schwer müssen am Umriss erkennbar sein, weil die Rüstung die Unterklasse bestimmt.
- Der Trupp wird aus denselben Teilen gebaut. Seine Startrüstungen können damit später auch Spieler tragen.

## Umsetzung in Unreal

Empfehlung aus der Recherche zu Unreal 5.9, noch nicht gemessen.

- **Zuerst:** Grundkörper und Teile folgen gemeinsam einer Hauptfigur ([Leader Pose](https://dev.epicgames.com/documentation/unreal-engine/working-with-modular-characters-in-unreal-engine)).
- **Für viele sichtbare Spieler:** Die Teile einer Kombination werden einmal zu einem Modell zusammengefügt und zwischengespeichert. Das wird gegen Mutable gemessen, das Paket von Epic für wandelbare Figuren.
- Über das Netz gehen nur die Nummern der angelegten Teile.
- Ein vollständiges Skelett mit identischer Ruhehaltung für alles. Übergänge mit gleichen Konturen und Gewichten in jeder Detailstufe.
- Gemeinsame Materialien. Kein eigener Bildersatz je Spieler.
- Gesicht als eigenes Teil, unter geschlossenem Helm ausgeblendet. Ein MetaHuman-Kopf auf unserem Körper ist möglich, wird aber zuerst nur an Garrity getestet.

## Damit 180 Teile zusammenpassen

[Main], noch nicht gebaut oder gemessen.

- **Ein Körper für alle Gewichte.** Schwer wird nach außen dicker, der Mensch darin bleibt gleich groß. Gelenke, Hände und Augenhöhe ändern sich nie.
- **Höchstmaß je Platz.** Für Helm, Brust, Handschuhe, Beine und Stiefel gibt es je eine Hüllform, in der jedes Teil bleiben muss. Dann passt jedes zu jedem, ohne dass man alle Mischungen von Hand prüft. Die Schulter lässt zum Beispiel immer Platz für den größten Helm.
- **Gleiche Anschlüsse** an Hals, Handgelenk, Taille und unter dem Knie. Jedes Teil reicht ein Stück unter das Nachbarteil, so entsteht auch zwischen Leicht und Schwer keine Lücke.
- **Arme und Beine machen Platz.** Bei breiter Brust oder dicken Beinen stellt das Spiel Arme und Beine etwas weiter. Der Wert steht beim Teil.
- Lose Teile wie Umhang, Flügel, Seil und Schürze bekommen eigene Knochen und gehören fest zu einem der fünf Plätze.
- **Gewicht beim Mischen:** Leicht zählt 0, Mittel 1, Schwer 2 Punkte je Teil. 0 bis 3 Punkte ergeben die leichte, 4 bis 6 die mittlere, 7 bis 10 die schwere Unterklasse. [Vorschlag]

## Prüfung

Alle Teile werden automatisch in gemischten Kombinationen getestet: stehen, rennen, ausweichen, zielen, hocken, liegen. Gesucht werden Lücken an den Übergängen und Teile, die sich durchdringen.

## Prüfung der Mischungen

Bei 36 Möglichkeiten je Platz gibt es rund 60 Millionen Kombinationen. Geprüft werden deshalb nur Teile, die sich berühren können: Helm mit Brust, Brust mit Handschuhen, Brust mit Beinen, Beine mit Stiefeln, Handschuhe mit Beinen. Das sind 6.480 Paare, jeweils in fünf Haltungen, automatisch. Auffällige Mischungen werden als Bild angesehen.

## Reihenfolge

1. Grundkörper und 01 Mittel in fünf Teilen, dazu die Hüllformen als Datei.
2. **Härtetest mit einzelnen Teilen:** Brust 07 Leicht, Helm 07 Schwer, Handschuhe 11 Schwer, Beine und Stiefel 03 Schwer, gemischt untereinander und mit 01 Mittel.
3. Die übrigen mittleren Rüstungen, danach Schwer und Leicht.

**Vorlagen:** Keine 180 Einzelbilder. Die Übersichten genügen als Vorderansicht, Rückseite und Seiten entwirft der 3D-Thread aus den Formen. Nur wenn das bei einem Design nicht reicht, kommt ein Bogen mit Rück- und Seitenansicht aller drei Gewichte dazu.

**Platz:** Gemessen am 2027-01-01 an zwei wechselbaren Rüstungen: roh rund 7,7 MB je Rüstung plus 29 MB für alle gemeinsam. 36 Rüstungen wären so roh rund 305 MB und passen nicht ins Spiel. Ziel sind gemeinsame Oberflächen und Anbauteile, kleine Farbmasken, nur die nahe Detailstufe in den Dateien und höchstens 30.000 Dreiecke je vollständiger Rüstung, zusammen höchstens 1,5 MB roh je Rüstung. Geplant waren 35 MB gepackt für Spieler, Waffen und Begleiter. Nach dem Härtetest und dem ersten Packlauf wird der Platz neu verteilt.
