# Tender Ovid · Kostümprobe

[Vorlage links, Blender rechts](pruefbilder/hoch-ovid-vergleich.webp) · [Hut](pruefbilder/hoch-ovid-fan.webp) · [Kragen und Brustzeichen](pruefbilder/hoch-ovid-hands.webp)

Die Gesprächskamera steht rund einen Meter vor dem Stoff. Ovid steht für die Anprobe in Spares Grundhaltung. Der Kopf aus mattem Ton zeigt nur die Passform. Im Spiel soll das Gesicht offen bleiben. Der Kopfring sitzt unter einem leichten, gestuften Fächer. Die rote Flamme wiederholt sich im Zeichen über den beiden Händen. Ihr Rot ist Email und gibt kein Licht ab.

## Übergabe

- [Blender-Szene](../../art-source/characters/ovid/Ovid_Probe.blend) und [Webmuster](../../art-source/characters/ovid/Jacquard.png) zusammen ablegen. Das Muster mit 1024 × 1024 Pixeln enthält im roten Kanal das Blattmotiv, im grünen die verschlungenen Fäden und im blauen die Abnutzung. Als lineare Daten lesen. Die Schaltung für Farbe, Faserglanz und Relief steht in der Szene. Goldkordeln, Leiterbahnen, gestufte Einfassungen und Medaillon sind modelliert.
- [FBX](../../art-source/export/characters/ovid/SK_Ovid_Probe.fbx) in Zentimetern mit Skelett, Stoff und Besatz. Der Platzhalterkopf und die Beleuchtung bleiben in Blender. Sechs Materialplätze, keine eingebetteten Bilder. In Unreal die Stoffe beidseitig anlegen. Die Vorschau verwendet Blender-Materialien und Studiolicht.
- [Messwerte](../../art-source/export/characters/ovid/probe.json) mit Einzelteilen und Dateigrößen. 50.304 Dreiecke für die Probe. Für die ganze Figur mit 80.000 Dreiecken bleiben 29.696. Bei Bedarf zuerst die verdeckten Stoffflächen entfernen und die feinen Goldbahnen in die Oberflächen übernehmen.

## Prüfung und Grenzen

Die Maße kommen aus den fünf Rumpfringen von Spare. Die 70 ursprünglichen Knochen bleiben erhalten. Zwei Ketten mit je drei Gelenken bewegen die Hutbänder, je ein Gelenk bewegt den Überwurf links und rechts. In fünf Stellungen von −4 bis +4 Grad prüft das Skript die Kleidung paarweise auf Schnitte. Zulässig sind nur die Verbindungen am Kopfring, am Kragen und an den oberen Nähten. Die Prüfung umfasst weder Selbstüberschneidungen innerhalb eines Teils noch vollständige Bewegungsabläufe. Die gespeicherte Szene wurde wieder geöffnet und die FBX zurückgelesen. Geprüft sind Höhe, Knochenzahl, Dreiecke und höchstens vier Gewichte je Punkt.

Die Probe endet am Rumpf und an den Ärmelansätzen. Hände, Gürtel, Werkzeug, untere Robe, endgültiger Kopf, weitere Detailstufen und die Prüfung in Unreal stehen aus. Keine externen Kopfdaten enthalten.

## Erneut bauen

1. In einem separaten Arbeitsordner Spares Datei aus dem Projektstand `548e8d34` unter `art-source/soldiers/spare.blend` mit Git LFS bereitstellen. Die Vorlage ist `_bmad-output/concept-art-figuren/ovid-04.webp` aus `f6650e68`.
2. [weave.py](../../art-source/characters/ovid/weave.py) mit Python, Pillow und NumPy ausführen. Das Skript schreibt das Muster neben die Blender-Datei.
3. [probe.py](../../art-source/characters/ovid/probe.py) über `art-source/world/reference/run.sh` mit dem absoluten Skriptpfad ohne Endung, der absoluten Spare-Datei, einem vorhandenen absoluten Bildordner und `final` aufrufen. Der gemeinsame Blender-Start begrenzt die Kerne und wartet auf freie Renderzeit. `test` liefert kleine Kontrollbilder. `export` arbeitet ohne Bilder.
4. [compare.py](../../art-source/characters/ovid/compare.py) mit dem Bildordner und der Vorlage ausführen. Es ergänzt den Studiohintergrund und setzt den Vergleich zusammen.
