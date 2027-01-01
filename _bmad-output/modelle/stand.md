# 3D-Modelle: Stand und Übergabe

Stand 1. Januar 2027. Ob ein Modell gut aussieht, entscheidet der User. Die Freigabe für den Läufer steht noch aus.

## Fertig zum Beurteilen: Läufer A1

Bilder in `bilder/`, Auswahl der Bewegungen in `laeufer-bewegung.mp4`.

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

## Sturmgewehr und Dienstpistole, dritte Fassung

Die Gehäuse sind nach der Rückmeldung neu gebaut. Dunkler Stahl, kleinere helle Schutzbleche, Schienen und ein gemeinsames Herstellerzeichen verbinden beide Waffen mit Spares Rüstung. Das Gewehr trägt ein kurzes Visier, ein gebogenes Magazin und eine offene Stütze. Die Pistole hat einen flacheren Schlitten. Der neue Mündungspunkt der Pistole steht in `Pistol.json`. Aktuelle Bilder sind `*-ansicht.webp` und `*-farbe.webp`. Die grauen Bilder zeigen den ersten Entwurf.

Die Modelle haben je vier Detailstufen, getrennte Teile für Magazin, Verschluss und Abzug sowie die Bewegungen `Fire` und `Reload` bei 30 Bildern/s. Nullpunkt am Griff, +X nach vorn. Die Hände gehören zur Spielfigur. Die Nachladebewegung bildet den Weg des Magazins und des Verschlusses ab. Handkontakt und Wechsel zum nächsten Magazin übernimmt das Spiel.

| Modell | Dreiecke von nah bis fern nach Rückimport | Export mit Bewegungen und JSON |
| --- | --- | --- |
| `art-source/export/rifle` | 24.800 / 12.896 / 5.930 / 2.290 | 2.107.245 Byte |
| `art-source/export/pistol` | 11.080 / 5.762 / 2.642 / 996 | 1.135.821 Byte |

Gemeinsamer Bildersatz `art-source/export/field` mit 1.024 × 1.024 Pixeln, 5.216.294 Byte. In Unreal `M_Field` mit D als Farbe, N als DirectX-Normalen und ORM ohne sRGB laden. Rot enthält Umgebungsschatten, Grün Rauheit, Blau Metallanteil. Die Blender-Dateien in `art-source/weapons` enthalten die drei Bilder mit dem für Blender passenden Grünkanal.

**Glutkammer.** Die Materialplätze `M_Ammo_Rifle` und `M_Ammo_Pistol` sind von der Waffe unabhängig. Auf beiden Seiten füllt sich UV0 entlang U von der Mündung zum Griff. Unterhalb von `Fill` leuchtet die Fläche. Bei 0 bleibt sie dunkel. Im Blender-Material lässt sich der Wert von 0 bis 1 einstellen. Das Spiel muss das Material und die Anbindung an die Munition in Unreal herstellen. Ein FBX enthält nur die Materialplätze. Die Vorschau zeigt eine rötliche Glut zur Unterscheidung vom Bernstein der Gegner.

Beide Blender-Dateien und alle zwölf FBX wurden zurückgelesen. Geprüft sind die eingebetteten Bilder, Skelett, Skalierung, Bewegungen und Füllrichtung in jeder Detailstufe. Der Unreal-Test steht aus.

## Spare

`art-source/soldiers/spare.blend`, Export in `art-source/export/spare`. Die Figur ist mit Helm 192 cm hoch, schaut nach +X und steht am Ursprung. Vier Detailstufen mit 26.774 / 14.726 / 6.966 / 3.177 Dreiecken. 4.912.270 Byte inklusive Prüfbewegung und JSON. Der Bildersatz ist derselbe wie bei den Waffen.

- Die sieben Teile unter `modules/` sind eine alternative Importmöglichkeit für austauschbare Ausrüstung. Zusammen 1.919.630 Byte mit Größenliste. Nur die benötigten Varianten ins Spiel nehmen.
- 64 Knochen, A-Pose, Wurzel `root`, `pelvis`, fünf Rücken- und zwei Halsknochen, Finger und Drehknochen. Eigene Proportionen. Zum Übertragen von Bewegungen in Unreal die Ketten für Rumpf, Kopf, Arme, Beine und Finger zuordnen und die Grundpose abgleichen. Der Aufbau folgt den Namen der Unreal-Mannequins. Er hat keine zusätzlichen IK- oder Korrekturknochen. Die Drehknochen sind für die Zuordnung vorhanden, die Panzerteile bewegen sich starr mit ihrem jeweiligen Gelenk.
- Die Lebensanzeige `M_Health` ist am Rucksack befestigt und separat austauschbar. UV0.U steigt von unten nach oben von 0 bis 1. Der gleiche Füllvergleich wie bei der Waffe funktioniert. Die Vorschau ist türkis, der ausgeschaltete Einsatz bleibt dunkel. Die endgültige Farbe und die Zeichen aus dem Interface legt das Spiel fest.
- Alle zwölf FBX wurden zurückgelesen. `AS_Spare_Fit` ist eine Prüfbewegung für die Gelenke. Übertragung fremder Bewegungen, Waffengriff und Lebenswerte im Spiel sind in Unreal 5.9 noch zu testen. Im Vergleich zur Vorlage sind die Finger schmaler und der Hüftbereich kantiger.

Neu bauen

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/soldiers/build_spare.py -- /tmp/dch2/export /tmp/dch2/src /tmp/dch2
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_field.py -- /tmp/dch2/export/spare /tmp/dch2/src/spare.blend
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/spare/modules
```

## Spucker A4, The Porter und gemeinsamer Bildersatz

Jedes Tier hat sechs einzeln abtrennbare Beine, zwei abtrennbare Panzerhälften und die gleiche Hierarchie aus 31 Knochen. Für jedes Tier dessen eigene Skalierung und Bewegungen verwenden. Alle 67 FBX wurden in Blender zurückgelesen. Angaben zu den Größen beziehen sich auf die Quellen für den Import, einschließlich JSON. Die Größe des gepackten Spiels ist noch offen.

| Ordner unter `art-source/export` | Dreiecke nah bis fern nach Rückimport | Bewegungen | Größe |
| --- | --- | --- | --- |
| `beetle_runner` mit gemeinsamem Bildersatz | 25.324 / 11.000 / 4.500 / 1.365 | 11 | 18.229.403 Byte |
| `beetle_spitter` | 24.552 / 11.000 / 4.500 / 1.387 | 9 | 4.511.506 Byte |
| `beetle_porter` | 39.188 / 10.999 / 4.499 / 1.330 | 11 | 5.503.535 Byte |

- **Läufer.** Für die gemeinsame Anordnung wurden die Bildkoordinaten neu berechnet. Die Punkte in allen vier Detailstufen und sämtliche Knochenbewegungen stimmen mit der vorherigen Fassung überein. Die elf Bewegungsdateien blieben unverändert. Durch den gemeinsamen Bildersatz sind die Oberflächen in der Nähe etwas gröber. Die ersten Bilder und das Läufervideo zeigen den früheren Bildersatz.
- **Bekannter Fehler beim Läufer.** Bei der Prüfung beider Fassungen tauchen Krallenspitzen im Galopp bis 26 cm, beim Sterben bis 30 cm in den Boden. Der Fehler liegt im Abrollen um das Fußgelenk. Die Bewegung bleibt bis zur Rückmeldung unverändert.
- **Spucker.** Rund 2,85 m lang und 1,60 m hoch. Bei `Spit` schwillt der bernsteinfarbene Kehlsack an. Bild 26 bei 30 Bildern/s löst den Schuss aus. `lip_cm_rest` im JSON mit dem Kopf bewegen. Zielmarkierung und Geschoss erzeugt das Spiel.
- **The Porter.** Rund 5,48 m lang und 2,92 m hoch. Das eingewachsene Tor sitzt an der Brust. Auf `ChargeWarn` folgt `ChargeRun`. Bei einem Treffer auf eine Säule zu `RamStuck` wechseln. Die Schwachstelle sitzt hinten. Das Spiel steuert Bewegung im Raum, Kollision und Schaden.
- **Bodenkontakt.** Für Spucker und Porter begrenzen die tatsächlichen Außenpunkte der Klauen und Platten das Abrollen und Zusammensacken. Auf der höchsten Detailstufe wurde jedes Einzelbild aller 20 Bewegungen geprüft. In Ruhe vor dem Abspielen können Krallen im Grundmodell bis 2,7 cm unter dem Ursprung liegen.
- **Vorschau.** `bilder/spucker-*.webp` und `bilder/porter-*.webp` zeigen die Modelle. `angriffe.mp4` zeigt die Bewegungen auf der Stelle. Die Vorderbeine stehen weiter auseinander als auf den Zeichnungen. Beim Porter wirken die Warnstreifen durch Spiegelung wie ein Keil.

## Als Nächstes

1. Rückmeldung des Users zum Läufer einarbeiten.
2. Läufer in Unreal 5.9 importieren lassen und Fehler hier beheben.
3. Waffen und Anzeigen in Unreal 5.9 testen.
4. Für den Hirten und den Schützen die bestätigten Entwürfe prüfen. Die drei freigegebenen Bildanfragen für Spare, A4 und The Porter sind verbraucht. Keine neuen Anfragen für die Waffen.

## Neu bauen

Aus dem Hauptordner des Repos. Nacheinander starten, `nice` lässt dem Rechner Luft.

Für alle drei Tiere zuerst die beiden Zielordner vorbereiten und dann den gemeinsamen Export starten.

```sh
mkdir -p /tmp/dch2/src /tmp/dch2/export
```

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/build_runner.py -- /tmp/dch2/export/beetle_runner /tmp/dch2/src/beetle_runner.blend --family
```

Modell- und Bewegungsprüfung. Das zweite Argument dient als Vergleichsmodell für den Läufer.

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/check_family.py -- /tmp/dch2/src art-source/beetles/beetle_runner.blend
```

Rückimport pro Ordner, jeweils mit dem Ergebnis `PROBLEMS 0`


```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/beetle_runner
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/beetle_spitter
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_fbx.py -- /tmp/dch2/export/beetle_porter
```

Vorschau und kurze Angriffsfolge

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/show_family.py -- /tmp/dch2/src /tmp/dch2/family
```

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/beetles/show_attacks.py -- /tmp/dch2/src /tmp/dch2/attacks
```

Ansichten. Statt `stills` gehen auch `broken`, `swarm` und `video`:

```sh
nice -n 15 blender -b --factory-startup -P art-source/beetles/show_runner.py -- /tmp/dch2/src/beetle_runner.blend /tmp/dch_build/show stills
```

Waffen, gemeinsame Oberflächen, Bewegungen, Exporte und Vorschau

```sh
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/weapons/build_weapons.py -- /tmp/dch2/export /tmp/dch2/src /tmp/dch2
```

Prüfung für Gewehr, für Pistole beide Vorkommen von `rifle` durch `pistol` ersetzen

```sh
nice -n 15 blender -b --factory-startup --python-exit-code 1 -P art-source/lib/check_field.py -- /tmp/dch2/export/rifle /tmp/dch2/src/rifle.blend
```

Graue Grundform

```sh
nice -n 15 blender -b --factory-startup -P art-source/weapons/preview_shape.py -- /tmp/dch_build/weapons grey
```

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

- **Gemeinsame Bilder.** Alle drei Tiere benutzen die drei Dateien unter `beetle_runner`. Der 2K-Bildersatz umfasst 144 Flächen und ist zu 80 Prozent belegt. Bei jeder Änderung der Anordnung alle Modelle und Bruchstücke gemeinsam exportieren. Die frühere Einzelanordnung passt dazu nicht mehr.
- **Struktur-Bild:** `T_Beetle_N.png` hat den Grünkanal für Unreal umgedreht. Die Blender-Datei enthält die passende Fassung für Blender.
- **ORE-Bild:** Rot ist Schatten in Fugen, Grün ist Rauheit, Blau ist Leuchten. In Unreal ohne sRGB laden.
- **Abbrechen:** Beim Körper den Knochen `vane_l` oder zum Beispiel `front_femur_l` ausblenden und das passende `SM_`-Teil am selben Gelenk erzeugen. Die Bruchfläche am Körper liegt schon darunter.
- **Alle sechs Beine teilen sich dieselben Flächen.** Eine Änderung in `legs()` wirkt überall.
- **Farbe der Bruchstellen nie rot**, siehe `paint_core` in `texkit.py`.
- **Blender-Dateien nur über das jeweilige Bauskript speichern**, nach `/tmp`, dann kopieren. Normales Speichern in Blender schreibt den privaten Benutzerordner in die Datei. Vor dem Push mit `zstd -dc DATEI | strings` prüfen. Vorschaubilder ohne Metadaten ablegen.
- **Git LFS:** Der Push-Hook ist nicht eingerichtet. Vor `git push` erst `git lfs push origin jam/modelle` ausführen.
