# Bruchstelle am Waldrand

![Blick aus Augenhöhe auf das ausgefahrene Loch an der Straße](bilder/Bruchstelle-Auge.webp)

Die Grundfläche misst 8 × 8 m. Das Muster zeigt den Übergang zwischen einer aufgegebenen Sperre und dem nassen Waldboden. Bei Tageslicht gehört der Wald außerhalb der Fläche zum HDRI. Für die Abendaufnahme ist das Muster zum Doppelstern aus dem Projekt ausgerichtet. Die beiden Sonnen stehen 4° und 7° hoch, mit 7° Abstand im Azimut. Die fernen Hügel sind Kulissen. Die Kamera liegt für diese Aufnahme 23 cm tiefer und blickt näher zum Horizont. Alle Aufnahmen sind in Cycles entstanden, ohne nachträglich eingesetzte Objekte. Der vorhandene Spielwald und die befahrbare Zufahrt bleiben unverändert.

## Ansichten

| Standpunkt | Prüffrage |
|---|---|
| [Zwei Sonnen](bilder/Bruchstelle-Abend.webp) | Wie bleiben die Silhouetten im Gegenlicht lesbar? |
| [Sperre](bilder/Bruchstelle-Sperre.webp) | Wie sehen Lack, Lunker, Jute und der aufgerissene Sack aus? |
| [Gesamter Ausschnitt](bilder/Bruchstelle-Ganz.webp) | Wo endet die Modellfläche? |
| [Reifenprofil](bilder/Bruchstelle-Profil.webp) | Wo haben sich die Stollen eingegraben und wo ist der Schlamm verrutscht? |
| [1 m über dem Boden](bilder/Bruchstelle-Spur.webp) | Wie greifen Reifenspur, Wasser und Abbruch ineinander? |
| [Etwa 2 m Abstand](bilder/Bruchstelle-ZweiMeter.webp) | Wie wirken die Materialien an Kabelrolle und Sperre? |
| [Bruchkante](bilder/Bruchstelle-Bruch.webp) | Sind Zuschlag, Rippenstahl und Plattendicke aus der Nähe zu erkennen? |
| [Baumfuß](bilder/Bruchstelle-Rinde.webp) | Wie tief sind die Furchen zwischen den Pilzen? |
| [Blatt](bilder/Bruchstelle-Blatt.webp) | Wie sehen Fraßlöcher, Rippen und eingerollte Ränder aus? |
| [Kapseln](bilder/Bruchstelle-Kapsel.webp) | Wie fällt das Licht durch die gerippten Hüllen? |
| [Graubild](bilder/Bruchstelle-Grau.webp) | Welche Details bleiben bei einheitlich matter Oberfläche einschließlich des Wassers sichtbar? |
| [Drahtbild](bilder/Bruchstelle-Draht.webp) | Wie ist die Blattfläche unterteilt? |

Die drei Nahkameras für Bruch, Rinde und Blatt zielen auf Punkte in rund 0,5 bis 0,65 m Entfernung. Die Flächen davor und dahinter liegen je nach Form näher oder weiter weg. Der Blattausschnitt im Drahtbild verwendet dieselbe Kamera wie das Farbbild.

## Geometrie und Karten

Der Generator zählt 14.007.466 Dreiecke an den platzierten Meshes, einschließlich mehrfach platzierter Geometrie, vor der Auswertung von Kurven und Modifikatoren. Dazu kommen unter anderem gerundete Blattadern und das spiralförmig gewickelte Kabel. Die Zahl ist kein Budget für die Laufzeit. Dies ist ein hochaufgelöstes Quellmodell. Eine Ableitung für Nanite, die Kollision, der Materialimport in Unreal und eine Messung im Spiel stehen aus.

- Boden, Betondecke und Borke haben jeweils 4096 × 4096 Pixel. Die Geometrie wird aus denselben Höhenfeldern erzeugt wie die Normalen. Das Profil der beiden Reifenspuren ist direkt in den Boden eingearbeitet. Versetzte Stollen, seitliche Schlammwülste und stellenweise verwischte Abschnitte folgen derselben Radlinie wie die flach gedrückten Gräser. Die Schollen liegen auf unterschiedlichen Höhen und haben eigene Seiten und Unterflächen.
- Faltenblatt, Lanzette und Nessel sind die drei Wuchsformen. Jede besitzt einen eigenen 2048er Kartensatz. Die 0,31 mm dünnen Kapselhüllen, die Jute der Sandsäcke und die Vorderseite der Betonsperre haben jeweils einen weiteren Satz. Bei Tag beleuchtet eine zusätzliche Flächenleuchte die Hüllen von hinten. Die Nahblätter sind 0,53 mm dick. In den entfernteren Gruppen entfallen Adern als eigene Geometrie und die kleinen Löcher.
- Der Warnlack teilt sich die UV-Fläche mit dem Schalungsbeton. Ausbrüche am oberen Rand verformen das Modell. Die Sandsäcke verwenden ein gedämpftes Federnetz mit vereinfachter Füllung und angenäherten Auflageflächen. Die obere Reihe drückt über vorgegebene Lastzonen auf die untere. Es gibt keine laufende Stoff- oder Sandsimulation.
- Ein Satz umfasst sRGB-Farbe, DirectX-Normalen und eine lineare ACTR-Karte. Rot enthält eine Näherung der Umgebungsverdeckung aus dem Höhenfeld, Grün die lokale Krümmung, Blau die relative Materialstärke und Alpha die Rauheit. Die Stärkekarte steuert die Durchleuchtung. Die Karten basieren auf dem Relief und sind keine Strahlmessungen durch das gesamte Modell.
- Weitere Werkstoffe wie Gummi, Stahl, Lack, Betonzuschlag, Moos und Pilzlamellen verwenden eigene Blender-Materialien mit Scans oder prozeduralen Details. [Quellen und Lizenzen](ki-und-assets.md) sind im Abschnitt Bruchstelle erfasst.

## Reproduktion

Vom Repository-Stamm mit Blender 5.3.1, curl und Python mit NumPy und Pillow ausführen. Die Originaldaten und die gepackte Arbeitsdatei liegen außerhalb des Spieleexports. Der erste Aufruf lädt CC0-Daten von Poly Haven.

```sh
python art-source/plants/breach/scans.py ../Bruchstelle/assets
```

```sh
python art-source/plants/breach/bake.py ../Bruchstelle/assets
```

```sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach/scene.py -- ../Bruchstelle all pack
```

```sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach/inspect_blend.py -- ../Bruchstelle/Bruchstelle.blend
```

```sh
python art-source/plants/breach/proof.py ../Bruchstelle
```

Der letzte Aufruf prüft die neun Kartensätze und schreibt die WebP-Aufnahmen in den Bilderordner dieser Dokumentation. Für eine Einzelansicht bei der Erzeugung etwa `Auge draft` anstelle von `all pack` angeben.
