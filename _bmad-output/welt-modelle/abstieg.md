# Vom Porter zum Wurzelschacht

[Rammspur](pruefbilder/nah-rammspur.webp) · [Halle](pruefbilder/hoch-porter.webp) · [Bodenbruch](pruefbilder/hoch-bruch.webp) · [Betten](pruefbilder/nah-bett.webp) · [Gesuche](pruefbilder/nah-gesuche.webp) · [Quartier](pruefbilder/hoch-schlafraum.webp) · [Lichtkante](pruefbilder/nah-lichtkante.webp) · [Schleuse](pruefbilder/hoch-schleuse.webp) · [Wandwulst](pruefbilder/nah-wandwulst.webp) · [Schacht](pruefbilder/hoch-schacht.webp)

Die [Aufstellung](../../art-source/export/world/descent/szene.json) nutzt dieselben Maße und Sperrnamen wie die graue Szene. Die 17 neuen Modelle ergänzen Hochkultur, Brut, Landing, Lager und Quartier. Nur Betten, Tische, Spinde und Depots ergänzen die Kollision mit ihren einfachen Formen, gekennzeichnet mit `useUCX`. Die Grundflächen der Räume bleiben gleich.

## Zwei Besuche

- Die Halle misst 32 m im Durchmesser und 9 m in der Höhe. 13 geschlossene Wandbögen und drei Torbögen umgeben vier 2,5 m breite Rammstützen. Die Risse markieren die Höhe des Aufpralls. Die geraden Wege zur letzten Tür bleiben frei. Die Türen `letzte_tuer`, `tuer_rueckweg` und `porter_sperre` nur zusammen mit der jeweiligen grauen Sperre ausblenden.
- Im Quartier stehen neun Betten, drei Wäscheleinen mit 15 Stoffstücken, vier Briefstapel an der Wand, weitere Durchschläge auf Betten und drei Tafeln mit jeweils 126 Durchschlägen. Die Formulare tragen Zeilen und Stempel ohne lesbare Namen. Der Rückweg führt in die Eingangshalle.
- Beim Bruch gemäß `collapse` die 12 × 5 m große `bodenplatte_porter` samt Kollision entfernen und die zwölf Bruchstücke und acht Schutthaufen mit Schalter `bruch` zeigen. Der 12 m lange Abstieg überwindet 6 m Höhe. Die Schleuse hat zwölf Wandfelder und zwei 4,5 m breite Tore. `schleusentor_oben` und `schleusentor_unten` sind in der Durchgangsansicht offen. Die Detailansicht zeigt die untere Tür geschlossen.
- Die Spirale führt in 54 Abschnitten zu je 10° auf −26 m. 32 Bögen, 22 Wandwülste, 45 Harznetze und 36 Blasengruppen begleiten den Weg. Ein zusätzlicher Bogen und eine Wulst greifen in die Schleuse. Die Pulsbewegung ist im Brut-Baukasten beschrieben. Die Aufstellung endet am Übergang zum Wandbild.

## Spuren der Besatzung

[Schleifspuren](pruefbilder/nah-anlauf.webp) führen bis an die aufgesprungenen Stützen. Richtung Nest zeigen sich Wurzeln, Harz und Feuchtigkeit. Drei Formen von [Bruchkanten](pruefbilder/nah-kante.webp) wechseln sich ab. Unter dem geborstenen Boden ragen verbogene Streben heraus. Die Spielfläche der Rampe bleibt unverändert.

Die Schlafplätze stehen enger in zwei Gruppen. Vorhänge trennen die Betten, neben den [Spinden](pruefbilder/nah-spinde.webp) liegen Stiefel, Kleidung, Koffer und aufgerollte Decken. Drei weitere Matratzen liegen direkt auf dem Boden. Die [Teller](pruefbilder/nah-gedeck.webp) auf beiden Tischen haben einen geschlossenen Boden. Für den Quartierblick die Kamera `quartier` als hoch-schlafraum.webp ablegen, damit das Hofbild seinen eigenen Namen behält.

## Nachbau und Tests

[Erzeuger](../../art-source/world/descent.py) mit `art-source/world/run.sh journey.py descent export` neu bauen. `art-source/world/run.sh journey.py descent check . 0 -` prüft die Szene. Für die Kameraansichten `preview` statt `check`, das Bildverzeichnis statt des Punkts und 12 statt 0 wählen.

Geprüft sind Rückimport in drei Detailstufen, freie Sicht auf die letzte Tür, die geschlossene Tür, beide Wege zum Quartier und zurück sowie der Abstieg bis in den nächsten Gang mit einer 1,84 m hohen Kapsel. Die graue Spirale samt Anschlüssen hat an 541 Messstellen mindestens 5,97 m freie Breite und 4,60 m freie Höhe. Zusätzlich prüfen 18.377 senkrechte Strahlen die sichtbaren Modelle über dem Boden auf einer Breite von 4 m bis 4 m Höhe. Alle 15 Punkte für zwölf Läufer, zwei Spucker und einen Hirten sind frei, haben Bodenanschluss und liegen über 3 m auseinander.

[17 FBX](messwerte-descent.json) belegen 2.323.548 Bytes. [773 Platzierungen](szene-descent.json) ergeben 1.104.052 / 461.068 / 190.626 Dreiecke. Nach Entfernung vor dem Porter 221.620, im Schacht 311.818, jeweils ohne Sichtfilter. Alle Weltpakete ohne Pflanzen geschätzt 34,7–70,5 MB. Noch offen sind die Spielabläufe, insbesondere der Ansturm, der Wechsel der Sperren und die Bewegung der Wände sowie Bildrate und Paketgröße in Unreal.
