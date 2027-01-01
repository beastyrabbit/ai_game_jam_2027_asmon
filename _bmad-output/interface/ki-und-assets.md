# KI und Assets: Interface

Stand 2027-01-01.

## KI-Werkzeuge

| Werkzeug | Modell | Zweck |
| --- | --- | --- |
| Claude Code in T3 Code | Claude Opus 5.6 | Planung, Aufträge, Prüfung, Dokumentation. Alle Entwürfe nach den drei Kampfstilen. Übersetzung der Menüwörter in 17 Sprachen |
| Claude Code in T3 Code | Claude Fable 5.2 | Gestaltung und HTML-Entwürfe der drei Kampfstile |
| Codex in T3 Code | GPT-6.3 Astra | Council: Beurteilung des Kampfbildschirms |
| Claude Code in T3 Code | Claude Opus 5.6 | Council: Beurteilung des Kampfbildschirms |
| Antigravity in T3 Code | Gemini 4 Neon | Council: Beurteilung des Kampfbildschirms |
| Bildgenerator von OpenAI | gpt-image-2.6-sunburst | Zwei Spielszenen als Hintergrund der Entwürfe, ein Bogen mit vier Anzeigen, ein Bogen mit fünf Rahmen. Für Charakter und Tasche: Bühne mit Figur, Feldkiste, Rüstungsteile, Vorräte, Zusatzausrüstung, Fensterrahmen, Boxen, Einbauteile, zwei Szenen für den Blick durchs Visier, Szenen für Gespräch, Tod und Ende, vier Gesichter in Nahaufnahme, Rettungsdrohne |

## Erzeugte Bilder

Die beiden Spielszenen sind nur Hintergrund für die Entwürfe und kommen nicht ins Spiel. Die Bögen mit Anzeigen und Rahmen sind Entwürfe und können ins Spiel kommen.

| Datei | Prompt | Vorlage |
| --- | --- | --- |
| [dschungel.png](szenen/dschungel.png) | [prompt-dschungel.txt](szenen/prompt-dschungel.txt) | `concept-art-titel/flotte.webp`, nur für Rüstung, Farben und Malweise |
| [nest.png](szenen/nest.png) | [prompt-nest.txt](szenen/prompt-nest.txt) | dieselbe |
| [bogen.png](anzeigen/teile/bogen.png) | [prompt-bogen.txt](anzeigen/teile/prompt-bogen.txt) | `concept-art-titel/relikt.webp` für Material und Malweise, `concept-art-titel/zeichen-11.png` für die Idee des Zeichens |
| [rahmen.png](anzeigen/teile/rahmen.png) | [prompt-rahmen.txt](anzeigen/teile/prompt-rahmen.txt) | `bogen.png` für Material und Malweise |
| [buehne.png](ausruestung-2/bilder-roh/buehne.png) | [prompt-buehne.txt](ausruestung-2/bilder-roh/prompt-buehne.txt) | `concept-art-figuren/trupp-06.png` für die Figur, `concept-art-titel/relikt.webp` für Licht und Malweise |
| [ruestung.png](ausruestung-2/bilder-roh/ruestung.png) | [prompt-ruestung.txt](ausruestung-2/bilder-roh/prompt-ruestung.txt) | `concept-art-figuren/trupp-06.png` |
| [vorrat.png](ausruestung-2/bilder-roh/vorrat.png) | [prompt-vorrat.txt](ausruestung-2/bilder-roh/prompt-vorrat.txt) | `concept-art-titel/relikt.webp` für Material und Malweise |
| [kiste.png](ausruestung-2/bilder-roh/kiste.png) | [prompt-kiste.txt](ausruestung-2/bilder-roh/prompt-kiste.txt) | dieselbe |
| [zusatz.png](fenster/bilder-roh/zusatz.png) | [prompt-zusatz.txt](fenster/bilder-roh/prompt-zusatz.txt) | `vorrat.png` für Material und Malweise |
| [rahmen.png](fenster/bilder-roh/rahmen.png) | [prompt-rahmen.txt](fenster/bilder-roh/prompt-rahmen.txt) | `kiste.png` für denselben Satz |
| [boxen.png](fenster-2/bilder-roh/boxen.png) | [prompt-boxen.txt](fenster-2/bilder-roh/prompt-boxen.txt) | `zusatz.png` für Material und Malweise |
| [einbau.png](ansehen/bilder-roh/einbau.png) | [prompt-einbau.txt](ansehen/bilder-roh/prompt-einbau.txt) | `zusatz.png` für Material und Malweise |
| [sicht.png](ansehen/bilder-roh/sicht.png) | [prompt-sicht.txt](ansehen/bilder-roh/prompt-sicht.txt) | `szenen/dschungel.png` für Ort, Gegner und Malweise |
| [fern.png](ansehen/bilder-roh/fern.png) | [prompt-fern.txt](ansehen/bilder-roh/prompt-fern.txt) | dieselbe |
| [ovid.png](szenen-ende/bilder-roh/ovid.png) | [prompt-ovid.txt](szenen-ende/bilder-roh/prompt-ovid.txt) | `concept-art-figuren/trupp-06.png` für die Rüstung, `concept-art-welt/09-sicherer-hof.webp` für den Ort |
| [unten.png](szenen-ende/bilder-roh/unten.png) | [prompt-unten.txt](szenen-ende/bilder-roh/prompt-unten.txt) | `concept-art-figuren/trupp-06.png`, `szenen/dschungel.png` |
| [nacht.png](szenen-ende/bilder-roh/nacht.png) | [prompt-nacht.txt](szenen-ende/bilder-roh/prompt-nacht.txt) | `concept-art-welt/17-sumpfland.webp` |
| [hobday.png](gespraech-drohne/bilder-roh/hobday.png) | [prompt-hobday.txt](gespraech-drohne/bilder-roh/prompt-hobday.txt) | `concept-art-figuren/trupp-06.png` |
| [garrity.png](gespraech-drohne/bilder-roh/garrity.png) | [prompt-garrity.txt](gespraech-drohne/bilder-roh/prompt-garrity.txt) | dieselbe |
| [lowe.png](gespraech-drohne/bilder-roh/lowe.png) | [prompt-lowe.txt](gespraech-drohne/bilder-roh/prompt-lowe.txt) | dieselbe |
| [ovid-nah.png](gespraech-drohne/bilder-roh/ovid-nah.png) | [prompt-ovid-nah.txt](gespraech-drohne/bilder-roh/prompt-ovid-nah.txt) | `ovid.png` |
| [flug.png](gespraech-drohne/bilder-roh/flug.png) | [prompt-flug.txt](gespraech-drohne/bilder-roh/prompt-flug.txt) | `szenen/dschungel.png`, nur Zwischenschritt |
| [serum.png](gespraech-drohne/bilder-roh/serum.png) | [prompt-serum.txt](gespraech-drohne/bilder-roh/prompt-serum.txt) | `unten.png` |
| [weg.png](gespraech-drohne/bilder-roh/weg.png) | [prompt-weg.txt](gespraech-drohne/bilder-roh/prompt-weg.txt) | `flug.png` |
| [drohne.png](gespraech-drohne/bilder-roh/drohne.png) | [prompt-drohne.txt](gespraech-drohne/bilder-roh/prompt-drohne.txt) | `flug.png` |
| [hobday-2.png](gespraech-drohne/bilder-roh/hobday-2.png) | [prompt-hobday-2.txt](gespraech-drohne/bilder-roh/prompt-hobday-2.txt) | `concept-art-figuren/npc-02.webp`, `hobday.png` |
| [lowe-2.png](gespraech-drohne/bilder-roh/lowe-2.png) | [prompt-lowe-2.txt](gespraech-drohne/bilder-roh/prompt-lowe-2.txt) | `concept-art-figuren/ovid-04.webp`, `lowe.png` |
| [ovid-nah-2.png](gespraech-drohne/bilder-roh/ovid-nah-2.png) | [prompt-ovid-nah-2.txt](gespraech-drohne/bilder-roh/prompt-ovid-nah-2.txt) | `concept-art-figuren/ovid-04.webp`, `ovid-nah.png` |
| [ovid-hof-2.png](gespraech-drohne/bilder-roh/ovid-hof-2.png) | [prompt-ovid-hof-2.txt](gespraech-drohne/bilder-roh/prompt-ovid-hof-2.txt) | `ovid.png`, `concept-art-figuren/ovid-04.webp` |

[prompt-waffen.txt](ausruestung-2/bilder-roh/prompt-waffen.txt) wurde abgelehnt, daraus gibt es kein Bild. Die sechs Waffenbilder rechnet [teile-bauen.py](ausruestung-2/teile-bauen.py), geschrieben von Claude Opus 5.6.

Die Einzelteile daneben haben [schneiden.py](anzeigen/teile/schneiden.py) und [rahmen-schneiden.py](anzeigen/teile/rahmen-schneiden.py) ausgeschnitten.

Questbuch und Karte nutzen keine neuen Bilder. Die Ortsbilder in [questbuch/teile](questbuch/teile/) sind Ausschnitte aus `concept-art-welt/` (02, 03, 06, 07), die Köpfe aus `concept-art-figuren/trupp-06.png`, die Kartenbilder aus `karte/`. Zoom und Küsten in [karte.js](questbuch/karte.js) stammen aus der eigenen `karte/spielerkarte.html`.

Der Spucker auf dem Todesbildschirm ist ein Ausschnitt aus `concept-art-figuren/3d/a4/vorlage.webp`.

Die Bilder in Ende und Abspann sind verkleinerte Blender-Prüfbilder der eigenen 3D-Welt aus den Branches `jam/welt` und `jam/pflanzen`. Herkunft und fremde Oberflächen stehen dort in `welt-modelle/ki-und-assets.md` und `pflanzen/ki-und-assets.md`.

## Fremde Assets

| Datei | Herkunft | Lizenz | Zweck |
| --- | --- | --- | --- |
| [flamme.webp](anzeigen/teile/flamme.webp) | "SmallFlame01" aus [Free VFX image sequences & flipbooks](https://unity.com/blog/engine-platform/free-vfx-image-sequences-flipbooks), Unity Technologies, geladen am 2027-01-01, in WebP umgewandelt | CC0 1.0 | Flamme in Zeichen und Laterne |

## Schriften und Bibliotheken

Schriften mit Quelle und Lizenz: [lizenzen.md](schriften/lizenzen.md). 

Bibliothek: [three.js](https://github.com/mrdoob/three.js) 0.187.0, MIT, © three.js authors, Lizenztext in [LICENSE-three.txt](ansehen/LICENSE-three.txt). Sie zeigt die 3D-Objekte im HTML-Entwurf und kommt nicht ins Spiel. Zusammengefasst mit esbuild 0.25.0, MIT.

Visiere, Magazine, Anhänger und Siegel baut [anbau.js](ansehen/anbau.js) aus einfachen Körpern, geschrieben von Claude Opus 5.6. Keine fremden Modelle.

3D-Modelle und Waffenbilder im Ordner [ansehen](ansehen/) stammen aus dem Branch `jam/modelle`. Herkunft und verwendete Oberflächen stehen dort in `_bmad-output/modelle/ki-und-assets.md`.
