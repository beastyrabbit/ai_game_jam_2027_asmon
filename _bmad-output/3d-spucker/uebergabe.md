# Übergabe · Spucker (Käfer A4 / Beetle Spitter) – Phase 1 (Rev 2)

Stand: 2027-01-02 · Branch: `jam/3d-spucker` · Prüfstelle: **Jam: 3D-Leitung**

## Ziel und Status

- **Abgenommen durch 3D-Leitung (zu `79b8715e`):** Fotostudie, 51-Knochen-/8-Sollbruch-Kompatibilität, Fall-3-Budgetplan und Werkstoffplan ([vorbereitung.md](vorbereitung.md), [ki-und-assets.md](ki-und-assets.md)).
- **Blockmodell-Korrekturrunde (Rev 2) abgeschlossen:** Alle vier Formpunkte der 3D-Leitung wurden gezielt in [blockmodell.py](../../art-source/enemies/spucker/blockmodell.py) behoben und mit den angeforderten schnellen Grau-Prüfbildern (Seite, Oben, Dreiviertel, Nah Kopf Ruhe & `Spit` Frame 24) über die gemeinsame Sperre neu gerendert.
- **Noch KEIN Hochmodell / 4K-Backen gestartet.** Bestehende Exporte unter `art-source/export/beetle_spitter/` bleiben unverändert.

## Umsetzung der 4 Korrekturpunkte der 3D-Leitung

| Punkt aus Sichtprüfung `79b8715e` | Änderung in Rev 2 (`blockmodell.py`) | Verifiziert in |
| --- | --- | --- |
| **1. Beine/Gelenke wie Spielzeug-Kugeln + Lampenschirme** | Glatte Gelenkkugeln durch gegliederte Chitin-Faltenbälge (`add_segmented_joint`) an Hüfte, Knie und Knöchel ersetzt; abstehende Schienbein-Trichter durch zwei eng anliegende, gestufte Kalkstein-Schalen (Kniekappe + gefurchte Schienbeinschiene) ersetzt; Rumpf mit ausgeprägten Chitin-Flankenrippen und Hüftbögen gegliedert; klobigere Klauenfüße mit Tarsus-Platte und gestaffelten Zehenschuppen. | [02-seite-grau.webp](bilder/02-seite-grau.webp), [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp) |
| **2. Linealgerade Rückennaht & dünne abstehende Platten** | Mittelnaht zwischen `vane_l` und `vane_r` organisch gewellt und leicht phasenversetzt verzahnt (ohne Y=0-Schnitt); alle drei Schichtstufen je Seite um ~6 cm enger an den Leib geschmiegt und merklich dicker ausgeformt (8,6–9,6 cm Wurzelstärke, 4,2–4,8 cm Bruchkante, ausgeprägter Rückenkamm). | [04-oben-grau.webp](bilder/04-oben-grau.webp), [02-seite-grau.webp](bilder/02-seite-grau.webp), [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp) |
| **3. Verdeckte Augen, Klappenpunkt in `Spit`, Kopf-Steckstellen, Fühleransatz** | Wangenschild mit eigener orbitaler Aussparung + separatem Brauenbogen über dunkler Augenhöhle → Augen & Lider vollständig frei lesbar. Mündungsklappen (`tusk_l/r`) als wandanliegende Innenfalten mit lokalem Wand-Pivot → kein schwebender Punkt mehr im Trichter bei `Spit` Frame 24. Eigener dunkler Halskragen beseitigt zackige Steckkanten. Fühlerwurzel um ~5,5 cm höher/weiter vorn angesetzt (`8,49 cm` Ruheabstand zum Flügel) mit durchgehendem Catmull-Rom-Übergang vom Stiel in die Blatt-Mittelrippe. | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp), [07-kehlsack-spit-extrem.webp](bilder/07-kehlsack-spit-extrem.webp) |
| **4. Kehlsack-Einbettung** | Kehlsack tief in eine überwölbte Kalkstein-Chitin-Kehlhaube (oben/seitlich) und eine gerippte dunkle Kehl-Wiege mit seitlichen Stützarmen (unten/hinten) eingebettet; matte, fein geäderte Oberfläche statt glänzendem Plastikkürbis. | [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp), [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp), [07-kehlsack-spit-extrem.webp](bilder/07-kehlsack-spit-extrem.webp) |

## Datenstand und technische Verifikation (Rev 2)

Aus dem letzten Fast-Lauf (`--shots fast`, Blender 5.3.1, unter `/tmp/jam-blender-render.lock`, reine Renderzeit 1 min 09 s):

- **Skelett:** exakt **51 Knochen**, unveränderte Namen, Hierarchie, Skalierung (`1.08`) und Orientierung zu `origin/jam/modelle:art-source/export/beetle_spitter/Beetle_Spitter.json`.
- **Abtrennteile (`parts`):** alle 8 Sollbruch-Pivots (`front/mid/rear_leg_l/r`, `vane_l/r`) exakt auf den Originalkoordinaten; 6 dunkle Sollbruch-Pfannen klar getrennt und organisch unter Hüftbögen eingebettet.
- **Bezugspunkte:** Mündungslippe exakt auf `lip_cm_rest = [114.91, 0.0, 131.54]` cm, Schwachstelle exakt auf `weak_spot_cm_rest = [76.68, 0.0, 71.28]` cm.
- **Umfang Blockmodell Rev 2:** 92 anatomische Teilnetze, **68.900 Dreiecke** (ohne Normalenkarten).
- **Außenmaße Ruhepose:** `X: [-153.64, +149.08] cm`, `Y: [-146.32, +146.32] cm`, `Z: [0.24, 160.46] cm` (alle 6 Füße sauber geerdet).
- **Abstands- und Kollisionsprüfung (cm):**
  - Ruhepose: Vorder-/Mittelbein `24,94 cm`, Mittel-/Hinterbein `23,57 cm`, Kehlsack/Vorderbein `30,55 cm`, Kehlsack Bodenabstand `49,92 cm`, Fühler/Flügel `8,49 cm`.
  - `Spit` Frame 24 (Kehlsack +43 % aufgebläht, Kopf `-11°`, Fühler `+16°`): Kehlsack Bodenabstand `45,78 cm`, Kehlsack/Vorderbein `20,44 cm`, Fühlerwurzel/Flügelvorderkante `0,47 cm` (Fühlerblatt selbst weit frei über dem Rücken, siehe Restpunkt #2).
  - `Run`-Extrem: Vorder-/Mittelbein `12,18 cm`, Mittel-/Hinterbein `28,79 cm` – kein Beinschnitt.

## Prüfbilder (volle Auflösung, WebP im Repo)

Alle Original-PNGs, die lokale `.blend`-Datei (`spucker_blockmodell.blend`) und `blockmodell_report.json` liegen gesichert außerhalb des Repos unter `~/.local/share/down-comes-heaven/spucker-block/`.

### Aktualisierte Prüfbilder Rev 2 (`--shots fast`)
| Ansicht | Datei | Prüfzweck |
| --- | --- | --- |
| Seite (ortho, grau) | [02-seite-grau.webp](bilder/02-seite-grau.webp) | Eng anliegende geschichtete Schienbein-Schalen, gegliederte Gelenke, anliegende Flügelplatten, Flankenrippen |
| Oben (ortho, grau) | [04-oben-grau.webp](bilder/04-oben-grau.webp) | Organisch gewellte Rückennaht, 6 klar getrennte Beinpaare, geschichtete Flügel, Fühlerstellung |
| Dreiviertel (persp, grau) | [05-dreiviertel-grau.webp](bilder/05-dreiviertel-grau.webp) | 1:1-Silhouettenvergleich mit `a4/vorlage.webp`, eingebetteter Kehlsack, freie Augen |
| Nahansicht Kopf/Kehlsack (Ruhe) | [06-nah-kopf-kehlsack.webp](bilder/06-nah-kopf-kehlsack.webp) | Freie dunkle Augenhöhle + Lid, überwölbte Kehlhaube + untere Stützarme, nahtloser Stiel→Blatt-Übergang |
| Nahansicht `Spit` Frame 24 | [07-kehlsack-spit-extrem.webp](bilder/07-kehlsack-spit-extrem.webp) | Aufgeblähter Kehlsack (+43 %), sauberer Innenkelch ohne Klappenpunkt, aufgerichtete Fühler |

*(Hinweis: `01-vorn-grau.webp`, `03-hinten-grau.webp`, `08-lauf-extrem-abstand.webp` und `09-gitternetz.webp` im selben Ordner stammen noch vom vorigen Voll-Lauf `79b8715e`, da für Rev 2 bewusst nur der kurze Fast-Lauf gefahren wurde.)*

## Selbst erkannte Restpunkte für Phase 2 (Hochmodell)

1. **Zehenschuppen-Übergänge (`02-seite-grau.webp`, `05-dreiviertel-grau.webp`):** Die drei gestaffelten Zehenschuppen zeigen am Blockout noch kleine Durchdringungsrauten mit dem dunklen Zehenkern. Im Hochmodell werden Zehenglieder, Schuppen und Klauenwurzel als zusammenhängende gegossene Anatomie geformt.
2. **Fühlerwurzel-Abstand im `Spit`-Extrem (`0,47 cm` in `07-kehlsack-spit-extrem.webp`):** Das Fühlerblatt schwingt hoch und völlig frei über den Flügeln, lediglich der kleine runde Wurzelsockel nähert sich bei `-11°` Kopfkippung der Vorderkante der ersten Flügelplatte. Zu Beginn von Phase 2 wird die vordere Flügelkante mittig um ~3 cm leicht ausgespart bzw. der Sockel 2 cm weiter vorn integriert.
3. **Kalkstein-Mikro- und Makrobrüche:** Das Blockmodell zeigt jetzt glaubwürdige Schichtdicken, Überhänge und die gewellte Mittelnaht; echte tiefe Querbrüche, gestufte Kalkstein-Abplatzer und unregelmäßige Verwitterungskanten entstehen gezielt im Phase-2-Hochmodell über die vorgemerkten CC0-Scans (`rock_boulder_cracked`, `marble_cliff_02`, `cliff_side`, `bark_platanus`).
4. **Untere Stützarme am Kehlsack (`06-nah-kopf-kehlsack.webp`):** Die beiden seitlichen Kehl-Stützarme betten den Sack bereits deutlich besser ein, wirken im Nahbild aber noch etwas wurstförmig. Im Hochmodell werden sie als flache, faltige Chitin-Hautfalten mit sauberem Übergang in den Brustpanzer ausmodelliert.

## Nachbau (mit gemeinsamer Rechnersperre)

Kurzer Prüflauf (5 Ansichten, ~1 min Renderzeit):
```sh
flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/enemies/spucker/blockmodell.py -- --out-local "$HOME/.local/share/down-comes-heaven/spucker-block" --out-repo "_bmad-output/3d-spucker/bilder" --shots fast
```

## Nächster Schritt

**Warten auf Freigabe der 3D-Leitung zu Rev 2.** Nach Freigabe startet Phase 2 (Hochmodell mit CC0-Scans, Ableitung LOD0 ~75–95k Dreiecke mit echten tiefen Geometrierissen, Backen für `M_Spucker_Kopf` 2048 & `M_Spucker_Koerper` Fall-3-fähig 1024 + geteilte 512er Detailkarten, HDRI- und Rückimportprüfung).
