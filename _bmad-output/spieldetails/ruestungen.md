# Rüstungen zum Wechseln

Stand 2027-01-01. Kennzeichnung wie im [Game-Design](game-design.md). Ausarbeitung: [Main], vom User änderbar.

## Vorgaben des Users

- Es gibt einen grundlegenden Körper. Rüstungsteile werden einzeln darübergezogen und lassen sich austauschen, zum Beispiel nur die Schuhe.
- Zehn Rüstungssets schon in der Demo, jedes mit eigenen Formen und eigenem 3D-Modell, nicht alle weiß und rot. Auch extravagante Formen sind erwünscht.
- Dazu zwei deutlich extravagantere Sets, an Classic WoW angelehnt, mit extremen Schultern und Helmen. Zusammen also zwölf. Entwürfe: [Sets 1 bis 10](../concept-art-figuren/sets-01.webp), [Sets 11 und 12](../concept-art-figuren/sets-11-12.webp).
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

## Prüfung

Alle Teile werden automatisch in gemischten Kombinationen getestet: stehen, rennen, ausweichen, zielen, hocken, liegen. Gesucht werden Lücken an den Übergängen und Teile, die sich durchdringen.

## Reihenfolge

1. Grundkörper und Startrüstung von Spare in fünf Teilen. Das ist die Vorlage für alle weiteren.
2. Ein zweites, ganz anderes Set. Es beweist, dass der Wechsel funktioniert.
3. Die übrigen Sets, sobald beide in Unreal gemischt getragen wurden. Ideen: [trupp-04.png](../concept-art-figuren/trupp-04.png) und neue Entwürfe.

**Offen:** Platz. Bisher sind für Spieler, Waffen und Begleiter 35 MB geplant. Zehn Sets mit 50 Teilen brauchen mehr oder müssen sich Oberflächen teilen. Die Größe wird am ersten Set gemessen.
