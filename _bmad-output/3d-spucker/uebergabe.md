# Übergabe · Spucker (Käfer A4 / Beetle Spitter) – Phase 1

Stand: 2027-01-02 · Branch: `jam/3d-spucker` · Prüfstelle: **Jam: 3D-Leitung**

## Ziel und Status

Phase 1 (Fotostudie, Anatomie-/Maß-/Platz-/Materialplan und leichtes Proportions-Blockmodell) ist abgeschlossen. Es wurde bewusst **noch kein Hochmodell** und **kein 4K-Backen** gestartet. Alle bestehenden Exporte unter `art-source/export/beetle_spitter/` blieben unverändert.

- Vorbereitung, Maße, Budgetplan (Fall 3) & Materialplan: [vorbereitung.md](vorbereitung.md)
- KI-Offenlegung, Fotostudie (>= 30 echte Fotos) & CC0-Scan-Kandidaten: [ki-und-assets.md](ki-und-assets.md)
- Prozedurales Blockmodell-Skript: [blockmodell.py](../../art-source/enemies/spucker/blockmodell.py)

## Datenstand und technische Verifikation

Aus dem letzten Lauf von `art-source/enemies/spucker/blockmodell.py` (Blender 5.3.1, unter gemeinsamer Sperre):

- **Skelett:** exakt **51 Knochen**, identische Namen, Hierarchie, Skalierung (`1.08`) und Orientierung zu `origin/jam/modelle:art-source/export/beetle_spitter/Beetle_Spitter.json`.
- **Abtrennteile (`parts`):** alle 8 Sollbruch-Pivots (`front/mid/rear_leg_l/r`, `vane_l/r`) exakt auf den Originalkoordinaten, 6 Beinpfannen visuell tief und dunkel vom Rumpf abgesetzt.
- **Bezugspunkte:** Mündungslippe exakt auf `lip_cm_rest = [114.91, 0.0, 131.54]` cm, Schwachstelle exakt auf `weak_spot_cm_rest = [76.68, 0.0, 71.28]` cm.
- **Umfang Blockmodell:** 85 getrennte anatomische Teilnetze, **41.732 Dreiecke** (leichtes Proportions-/Form-Blockmodell ohne Normalenkarten).
- **Außenmaße Ruhepose:** `X: [-152.84, +148.14] cm`, `Y: [-145.50, +145.50] cm`, `Z: [0.10, 160.46] cm` (alle 6 Füße sauber und flächig geerdet).
- **Abstands- und Kollisionsprüfung (cm):**
  - Ruhepose: Vorder-/Mittelbein `24,44 cm`, Mittel-/Hinterbein `27,15 cm`, Kehlsack/Vorderbein `31,38 cm`, Kehlsack Bodenabstand `49,64 cm`, Fühler/Flügel `4,63 cm`.
  - `Spit` Frame 24 (Kehlsack +43 % aufgebläht, Kopf `-11°`, Fühler `+16°`): Kehlsack Bodenabstand `45,31 cm`, Kehlsack/Vorderbein `20,69 cm`, Fühler/Flügel `1,63 cm` (knapp, siehe Schwäche #5).
  - `Run`-Extrem (gegenläufiger Dreibein-Schritt): Vorder-/Mittelbein `15,05 cm`, Mittel-/Hinterbein `27,93 cm` – kein Beinschnitt.

## Prüfbilder (volle Auflösung, WebP im Repo)

Alle Original-PNGs, die lokale `.blend`-Datei (`spucker_blockmodell.blend`) und `blockmodell_report.json` liegen gesichert außerhalb des Repos unter `~/.local/share/down-comes-heaven/spucker-block/`.

| Ansicht | Datei | Prüfzweck |
| --- | --- | --- |
| Vorn (ortho, grau) | [01-vorn-grau.webp](bilder/01-vorn-grau.webp) | Niedriger gedrungener Stand, ein einzelner Kehlsack zentral unter dem Trichter, 6 getrennte Beinansätze, Symmetrie |
| Seite (ortho, grau) | [02-seite-grau.webp](bilder/02-seite-grau.webp) | Tiefer Schwerpunkt, 3 klar getrennte Beinpaare, schräg nach oben offene Hornmündung, gestaffelte Flügelschichten |
| Hinten (ortho, grau) | [03-hinten-grau.webp](bilder/03-hinten-grau.webp) | Rückennaht zwischen `vane_l`/`vane_r`, überlappende Hinterplatten, hintere Hüftpfannen |
| Oben (ortho, grau) | [04-oben-grau.webp](bilder/04-oben-grau.webp) | Exakt 3 Beinpaare (6 Gliedmaßen ohne Zusatzbeine), klare Gelenkabstände, geschichteter Flügelumriss |
| Dreiviertel (persp, grau) | [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp) | 1:1-Silhouettenvergleich mit `_bmad-output/concept-art-figuren/3d/a4/vorlage.webp` |
| Nahansicht Kopf/Maul/Kehlsack/Fühler | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp) | Gerippter Trichter-Innenraum, Wangenkragen, Kehlsack in Ruhe, Fühlerstiel und Blattrippe |
| `Spit`-Extrem (Frame 24) | [07-kehlsack-spit-extrem.webp](bilder/07-kehlsack-spit-extrem.webp) | Aufgeblähter Kehlsack (+43 %), aufgerichtete Fühler, freier Abstand zu Vorderbeinen |
| `Run`-Extrem (Seite) | [08-lauf-extrem-abstand.webp](bilder/08-lauf-extrem-abstand.webp) | Freier Schwenkraum der 3 Beinpaare ohne gegenseitiges Schneiden |
| Gitternetz (Dreiviertel) | [09-gitternetz.webp](bilder/09-gitternetz.webp) | Saubere Quad-Verteilung, echte Wandstärken und getrennte Baugruppen |

## Vergleichstabelle: Vorlagen vs. Blockmodell Phase 1

| Körperteil / Werkstoff | Was Fotos & `a4/vorlage.webp` zeigen | Was das Blockmodell Phase 1 zeigt | Was noch fehlt (Phase 2) |
| --- | --- | --- | --- |
| **Gesamtsilhouette & Stand** | Gedrungener, tiefer, schwerer Sechsbeiner auf breiten Klauenfüßen; keine Stelzenbeine | Passt exakt in Proportion, Schwerpunkt und Bodenhaftung (`Z_min = 0,1 cm`) | Feine Gewichtsverlagerung an den Gelenkhäuten und Bodenschmutz |
| **Geschichtete Kalkstein-Flügel (`vane_l/r`)** | Drei gestaffelte dicke Kalkplatten je Seite mit echten Überhängen, Rissen und Fugenmoos | Drei massive, überlappende Schichtplatten je Seite mit Untergriffen und gekerbtem Saum | Echte tiefe Querbrüche, gestufte CC0-Kalkstein-Verschiebung, unregelmäßige natürliche Rückennaht, dynamisches Fugenmoos |
| **Organische Hornmündung (`head`, `tusk_l/r`)** | Gerippter, leicht gewellter organischer Trichter (*Craterellus*), dunkler gerippter Innenkelch | Schräger, asymmetrisch gerippter Horntrichter mit dickem Rand und tiefem Innenkelch | Feine Längsfaserung (`bark_platanus`), organische Wandfalten-Klappen statt kleinem Klappen-Blockout |
| **Bernstein-Kehlsack (`organ`)** | Ein einzelner, feucht gespannter, gerippter, durchscheinender Kehlsack (*Hyla*, *Fregata*) | Klar abgesetzter, gerippter birnenförmiger Kehlsack in Ruhe und +43 % aufgebläht | Feine Aderstruktur, gebackene Dickekarte (ARCT-A), UE5-Subsurface-Scattering & pulsierendes Innenleuchten |
| **Blattfühler (`fan_l/r`)** | Kurze, steife Stiele mit geäderten ovalen Blattfächern hinter der Hornbasis | Bogige Stiele mit gerippten ovalen Blattfächern oberhalb des Panzers | Weicher organischer Übergang Stiel → Blatt, durchbrochene/feinere Aderreliefs, mehr Luft im `Spit`-Extrem |
| **Augen, Lider & Wangenschild (`head`, `lid_l/r`)** | Dunkle, nicht leuchtende Augen geschützt unter geschichteten Wangenschilden | Wangenschilde und Frontalbraue vorhanden, aber Augen teilweise verdeckt | Eigene ausgeformte Augenhöhle im Kopfschild, facettiertes dunkles Auge, sauberes Hornlid |
| **6 Beine & Sollbruch-Pfannen** | 3 klar getrennte schwere Beinpaare, dunkle Gelenkpfannen, wuchtige Schienbein-Manschetten, 3-zehige Klauen | Exakte 6 dunkle Sollbruch-Pfannen, sichtbare dunkle Knie/Knöchel, wuchtige Manschetten, 3-zehige Füße | Echte vertikale Kalkrisse und Abplatzer an Manschetten, geschuppte Chitin-Zehenglieder, Gelenkfalten |

## Selbst erkannte konkrete Schwächen am Blockmodell (vor Phase 2 zu beheben)

1. **Augen und Lider werden vom Wangenschild teilweise geschnitten (`06-nah-kopf-kehlsack.webp`):** Durch die breite Lage von `Spucker_Cheek_Shields` sitzen `Spucker_Eyes` und `Spucker_Eyelid_l/r` teilweise im Kalkschild statt in einer sauber ausgesparten Augenhöhle. Muss im nächsten Schritt freigestellt werden, damit die dunklen Augen und die `Blink`-Bewegung klar lesbar bleiben.
2. **Sichtbarer kleiner Klappenrest im oberen Trichter bei `Spit` Frame 24 (`07-kehlsack-spit-extrem.webp`):** Beim Schrumpfen der inneren Mündungsklappen (`tusk_l/r`) um den äußeren Pivot erscheint ein kleiner dunkler Punkt an der oberen Innenwand. Die Klappen müssen in Phase 2 als anliegende innere Muskelfalten mit lokalem Wand-Pivot umgebaut werden.
3. **Zackige Steckübergänge am Kopf/Hals und zu gerade Rückennaht (`03-hinten-grau.webp`, `04-oben-grau.webp`, `06-nah-kopf-kehlsack.webp`):** Zwischen Wangenschild, Kehlsack-Wurzel und Rumpf sind noch scharfkantige Durchdringungen sichtbar; die Mittelnaht zwischen `vane_l` und `vane_r` läuft noch zu linealgerade und braucht organisch gewellte, gegeneinander versetzte Plattenränder.
4. **Beinmanschetten und Zehenplatten noch zu glatt (`02-seite-grau.webp`, `05-dreiviertel-grau.webp`):** Die Grundform der Schienbein-Manschetten stimmt, aber die Flächen sind im Blockout noch zu sauber/konisch und ohne echte tiefe Kalkstein-Längsrisse, Abplatzer und gestufte Zehenschuppen (Hauptaufgabe des Hochmodells mit CC0-Scans).
5. **Knapper Fühlerabstand im `Spit`-Extrem (`1,63 cm`) und abrupter Stiel-Blatt-Ansatz (`06-nah-kopf-kehlsack.webp`, `07-kehlsack-spit-extrem.webp`):** Der Stiel nähert sich beim Nach-hinten-Kippen des Kopfes stark der vorderen Flügelkante und geht zu stufig ins Blatt über. In Phase 2 den Ansatz ~5 cm höher/weiter vorn aus der Hornbasis führen und Stiel und Mittelrippe organisch ineinander überleiten.

## Nachbau (mit gemeinsamer Rechnersperre)

```sh
flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/enemies/spucker/blockmodell.py -- --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" --out-repo "_bmad-output/3d-spucker/bilder"
```

## Nächster Schritt

**Warten auf Rückmeldung und Urteil der 3D-Leitung zu Phase 1.** Erst nach Freigabe startet Phase 2:
1. Behebung der 5 oben benannten Anatomie-/Übergangsmängel (Augenhöhlen, Mündungsklappen-Pivot, Fühleransatz, organische Rückennaht).
2. Hochmodell (mehrere Millionen Dreiecke) mit CC0-Scan-Verschiebung (groß/mittel/fein) für geschichteten Kalkstein, dunkles Chitin, geripptes Horn, Ader-Kehlsack und geäderte Blattfühler.
3. Spielmodell-Ableitung (LOD0 ~75–95k Dreiecke mit echten tiefen Geometrierissen) + Backen für `M_Spucker_Kopf` (2048) und `M_Spucker_Koerper` (2048 / Fall-3-Vorbereitung 1024) + gemeinsame 512er Detailkarten + HDRI-Prüfbilder (gesamt, 2 m, 50 cm, grau, Draht, Bewegung) + Rückimport- und UV-Prüfung.
