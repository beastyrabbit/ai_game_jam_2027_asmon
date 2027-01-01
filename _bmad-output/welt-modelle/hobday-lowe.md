# Hobday und Lowe · erste Kostümproben

Beide Oberkörper stehen in der Blender-Szene wie beim Gespräch. Die neutralen Köpfe dienen nur der Passform. Alter, Gesicht und Haare bleiben offen. Nur Ovid trägt Weiß. Der helle Panzerlack der Wache ist sandfarben.

## Keeper Hobday

[Vergleich mit npc-02.webp](pruefbilder/hoch-hobday-vergleich.webp) · [Kragen und Revers](pruefbilder/hoch-hobday-detail.webp) · [Flicken und Ärmel](pruefbilder/hoch-hobday-side.webp)

Der Kommandant steht aufrecht und hält die Unterarme hinter dem Rücken. Die dunkelblaue Paradeuniform hat zwei Reihen Messingknöpfe, einen hohen Kragen und ein weinrotes Revers. Olivfarbener Köper aus einer Felduniform ersetzt die Ärmel und Teile der Seiten. Hellbraunes Segeltuch aus einer dritten Uniform sitzt unter dem Arm und unter dem Gürtel. Die sichtbaren Reparaturstiche sind einzeln modelliert. Die Knöpfe und Kanten bleiben gepflegt.

[Blender](../../art-source/characters/hobday/Hobday_Probe.blend) · [FBX](../../art-source/export/characters/hobday/SK_Hobday_Probe.fbx) · [Messwerte](../../art-source/export/characters/hobday/probe.json) · [Skript](../../art-source/characters/hobday/probe.py)

## Lowe

[Vergleich mit ovid-04.webp](pruefbilder/hoch-lowe-vergleich.webp) · [Namensschild und Brustschutz](pruefbilder/hoch-lowe-detail.webp) · [Helm und Manschetten](pruefbilder/hoch-lowe-side.webp)

Die zu große Jacke bildet Staufalten über den umgeschlagenen Manschetten. Der hohe Kragen steht vom Hals ab. Das geliehene Schild trägt vorläufig den frei gewählten Namen **Voss**. Die Geschichte legt den früheren Besitzer nicht fest. Für die Anprobe trägt Lowe braune Handschuhe. In der Vorlage sind die Hände unbedeckt. Die Handschuhe sind für diese Pose geformt und jeweils an die Hand gebunden. Der Helm folgt der rechten Hand. Für einen späteren Griffwechsel sind Fingerbewegungen und eine zweite Handposition nötig.

[Blender](../../art-source/characters/lowe/Lowe_Probe.blend) · [FBX](../../art-source/export/characters/lowe/SK_Lowe_Probe.fbx) · [Messwerte](../../art-source/export/characters/lowe/probe.json) · [Skript](../../art-source/characters/lowe/probe.py)

## Maße und Prüfung

| Probe | Dreiecke ohne Kopf | Rest bis 80.000 | FBX in Bytes |
| --- | ---: | ---: | ---: |
| Hobday | 59.252 | 20.748 | 2.602.236 |
| Lowe mit Helm | 62.860 | 17.140 | 2.819.868 |

Die [gemeinsame Stoffdatei](../../art-source/characters/outpost/Service.png) mit 1024 × 1024 Pixeln belegt einmal 2.640.178 Bytes. Rot enthält den Wollstoff, Grün den Köper und Blau die gröbere Bindung des Segeltuchs. Die Karte wird linear gelesen. Das Farbattribut Wear steuert Gebrauchsspuren. Die Stoffe, das Leder, die Metalle und der abgeplatzte Lack nutzen für beide Figuren dieselben Materialfunktionen.

Die FBX enthält Spares Grundhaltung, Materialplätze, Farbwerte und Gewichte. Die Blickrichtung und die jeweilige Armhaltung sind in den Blender-Dateien gespeichert. Die Vergleichsbilder zeigen den Ausschnitt der Vorlage links und die Probe rechts. Die Detailbilder zeigen den Stoff aus rund einem Meter Entfernung.

In der Anprobe prüft das Skript beide Ärmel gegen die Schulterplatten und den Gürtel. Bei Lowe prüft es zusätzlich den Helm gegen Brustschutz, Jacke, Gürtel, Ärmel und Handschuhe sowie den Brustschutz gegen die Jacke. Angenähte und befestigte Teile haben Kontaktflächen. Die Tests decken weder Selbstüberschneidungen noch spätere Bewegungen ab. Nach dem Öffnen der gespeicherten Szene und dem FBX-Import werden Stoffdatei, Einzelmaße, Dreiecke, 70 Knochen, Farbattribute und höchstens vier Gewichte je Punkt geprüft.

Die Proben enden unter dem Gürtel. Ganze Figuren, Gesichter, weitere Detailstufen, Animationen, Unreal-Materialien und die Prüfung in Unreal stehen aus. Die Größen sind Quelldateien und Exporte vor dem Packen.

## Erneut bauen

1. [cloth.py](../../art-source/characters/outpost/cloth.py) mit Python, Pillow und NumPy ausführen. Die gemeinsame Datei neben [tailor.py](../../art-source/characters/outpost/tailor.py) lassen. Die Ordner hobday, lowe und outpost liegen nebeneinander.
2. Spares Blender-Datei aus dem Projektstand `548e8d34` mit Git LFS bereitstellen. Als Eingabe dient `art-source/soldiers/spare.blend`. Der Generator liest nur Skelett und Maße.
3. Je Figur `art-source/world/reference/run.sh` mit dem absoluten Pfad zu ihrem Skript ohne Endung, der absoluten Spare-Datei, einem vorhandenen absoluten Bildordner, dem Modus und dem Ordnernamen `hobday` oder `lowe` aufrufen. Der gemeinsame Start begrenzt die Kerne und wartet auf freie Renderzeit. `test` liefert kleine Kontrollbilder, `export` erzeugt die Dateien, `final` liefert beides.
4. [compare.py](../../art-source/characters/outpost/compare.py) mit dem Bildordner und den Vorlagen `npc-02.webp` und `ovid-04.webp` in dieser Reihenfolge aufrufen. Beide Vorlagen stammen aus `_bmad-output/concept-art-figuren/` im Stand `984d552`.
