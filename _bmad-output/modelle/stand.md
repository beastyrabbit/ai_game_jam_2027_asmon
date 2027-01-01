# 3D-Modelle: Stand und Übergabe

Stand 1. Januar 2027. Ob ein Modell gut aussieht, entscheidet der User. Die Freigabe für den Läufer steht noch aus.

## Fertig zum Beurteilen: Läufer A1

Bilder in `bilder/`, alle Bewegungen nacheinander in `laeufer-bewegung.mp4`.

| Datei in `art-source/export/beetle_runner/` | Inhalt |
| --- | --- |
| `SK_Beetle_Runner.fbx` | Modell mit Skelett, 31 Knochen, 25.324 Dreiecke |
| `SK_Beetle_Runner_LOD1.fbx`, `_LOD2`, `_LOD3` | Detailstufen mit 11.000, 4.500 und rund 1.400 Dreiecken |
| `AS_Beetle_Runner_*.fbx` | 11 Bewegungen mit 30 Bildern je Sekunde |
| `SM_Beetle_Runner_vane_*`, `*_leg_*` | 8 abgebrochene Teile, je 1.300 bis 1.748 Dreiecke, Nullpunkt am Gelenk |
| `T_Beetle_D`, `_N`, `_ORE` | Farbe, Struktur und Masken in 2K |
| `Beetle_Runner.json` | gemessene Dreiecke, Dateigrößen, Drehpunkte und Laufgeschwindigkeiten |

Maße in Ruhehaltung: 262 cm lang mit Krallen, 242 cm breit mit Beinen, 171 cm hoch. Blickrichtung +X, Nullpunkt am Boden.

### Bewegungen

`Idle`, `Walk` (107 cm/s), `Run` (492 cm/s), `ChargeWarn`, `ChargeRun` (656 cm/s), `AttackLunge` (Treffer bei Bild 12 bis 13), `HitFront`, `HitLeft`, `HitRight`, `Stagger`, `Death`. Alle laufen auf der Stelle. Bei genau diesen Geschwindigkeiten rutschen die Füße nicht.

### Geprüft

- Der Export wurde in Blender zurückgelesen: Maße in Zentimetern, Skalierung 1, Wurzelknochen `root`, keine losen Punkte, höchstens 3 Knochen je Punkt.
- 50 Läufer im Mittel 34 m entfernt, mit LOD2: Rückenspitzen und Bernstein bleiben erkennbar.
- Rückenplatte und Vorderbein abgebrochen: Die Bruchstellen sind ocker bis grünlich.

### Nicht geprüft

- **Import in Unreal.** Auf dem Mac liegt nur 5.8, deshalb blieb Unreal zu. Achsen, Größe, Skelett und Bewegungen muss 5.9 bestätigen.
- Größe im fertigen Spiel. Gerechnet sind die drei Bilder rund 11 MB vor dem Packen, gemessen ist das nicht.
- Leistung mit 100 Gegnern.

### Was zur Vorlage noch fehlt

- Die Beinpanzer wirken glatter und röhrenförmiger als auf dem Bild, das Holzige und Zerklüftete fehlt teilweise.
- Das Moos besteht aus Polstern. Die hängenden Fäden fehlen.
- Der Kopf sieht stärker nach Vogelschnabel aus als in A1. Von der Seite verdecken die Hauer das offene Maul.
- Beim Sterben bleibt der Körper bauchwärts liegen, er kippt nicht ganz um.

## Gesichert, nicht ausgearbeitet: Waffen

`art-source/weapons/sidearms.py` baut Sturmgewehr und Dienstpistole als Grundform. Magazin, Verschluss oder Schlitten und Abzug sind eigene Teile. Bilder in `bilder/gewehr-*.webp` und `bilder/pistole-*.webp`.

Es fehlen: Zustimmung des Users zur Form, Oberflächen, Abnutzung, Detailstufen, Skelett, Nachladebewegung und Export. Auf dem Pistolenbogen ist das herausgezogene Magazin unten angeschnitten.

## Als Nächstes

1. Rückmeldung des Users zum Läufer einarbeiten.
2. Läufer in Unreal 5.9 importieren lassen und Fehler hier beheben.
3. Grundform der Waffen zeigen, danach ausarbeiten.
4. Spare, Spucker A4, The Porter aus A3, danach Hirte und Schütze. Für Spare, A4 und The Porter ist je **eine** Bildanfrage freigegeben, keine davon ist verbraucht. Für die Waffen sind keine weiteren Anfragen erlaubt.

## Neu bauen

Aus dem Hauptordner des Repos. Nacheinander starten, `nice` lässt dem Rechner Luft.

Modell, Bilder, Bewegungen und Export:

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -P art-source/beetles/build_runner.py -- /tmp/dch_build/export /tmp/dch_build/beetle_runner.blend
```

Export prüfen, erwartet wird `PROBLEMS 0`:

```sh
nice -n 15 blender -b --factory-startup -P art-source/lib/check_fbx.py -- /tmp/dch_build/export
```

Ansichten. Statt `stills` gehen auch `broken`, `swarm` und `video`:

```sh
nice -n 15 blender -b --factory-startup -P art-source/beetles/show_runner.py -- /tmp/dch_build/beetle_runner.blend /tmp/dch_build/show stills
```

Waffen, `grey` oder `color`:

```sh
nice -n 15 blender -b --factory-startup -P art-source/weapons/preview_shape.py -- /tmp/dch_build/weapons grey
```

Der Bau des Läufers dauert etwa eine Minute, das Video etwa 20 Minuten.

## Aufbau der Skripte

| Skript | Aufgabe |
| --- | --- |
| `lib/meshkit.py` | Platten, Röhren, Moos, Anordnung der Bilder |
| `lib/texkit.py` | berechnete Oberflächen je Material |
| `lib/blkit.py`, `lib/rigkit.py` | Blender-Objekte, Vorschau, Skelett, Bewegungen |
| `lib/hardkit.py` | kantige Bauteile für Waffen |
| `beetles/runner.py` | Form und Gelenke des Läufers |
| `beetles/motion.py` | Bewegungen, gelten für die ganze Käferfamilie |
| `beetles/family.py` | gemeinsamer Bildersatz und Material |

## Worauf man achten muss

- **Bildersatz:** Der Läufer füllt 76 Prozent der 2K-Fläche. Kommen A4 und A3 dazu, müssen alle Körper gemeinsam durch `family.layout`. Dann ändern sich die Bildpositionen, und der Läufer muss neu exportiert werden.
- **Struktur-Bild:** `T_Beetle_N.png` hat den Grünkanal für Unreal umgedreht. In Blender wirkt es deshalb falsch herum.
- **ORE-Bild:** Rot ist Schatten in Fugen, Grün ist Rauheit, Blau ist Leuchten. In Unreal ohne sRGB laden.
- **Abbrechen:** Beim Körper den Knochen `vane_l` oder zum Beispiel `front_femur_l` ausblenden und das passende `SM_`-Teil am selben Gelenk erzeugen. Die Bruchfläche am Körper liegt schon darunter.
- **Alle sechs Beine teilen sich dieselben Flächen.** Eine Änderung in `legs()` wirkt überall.
- **Farbe der Bruchstellen nie rot**, siehe `paint_core` in `texkit.py`.
- **.blend nur über `build_runner.py` speichern**, nach `/tmp`, dann kopieren. Normales Speichern in Blender schreibt den privaten Benutzerordner in die Datei. Vor dem Push mit `zstd -dc DATEI | strings` prüfen. Vorschaubilder ohne Metadaten ablegen.
- **Git LFS:** Der Push-Hook ist nicht eingerichtet. Vor `git push` erst `git lfs push origin jam/modelle` ausführen.
