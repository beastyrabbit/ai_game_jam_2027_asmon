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
| Bildgenerator von OpenAI | gpt-image-2.6-sunburst | Zwei Spielszenen als Hintergrund der Entwürfe, ein Bogen mit vier Anzeigen, ein Bogen mit fünf Rahmen |

## Erzeugte Bilder

Die beiden Spielszenen sind nur Hintergrund für die Entwürfe und kommen nicht ins Spiel. Die Bögen mit Anzeigen und Rahmen sind Entwürfe und können ins Spiel kommen.

| Datei | Prompt | Vorlage |
| --- | --- | --- |
| [dschungel.png](szenen/dschungel.png) | [prompt-dschungel.txt](szenen/prompt-dschungel.txt) | `concept-art-titel/flotte.webp`, nur für Rüstung, Farben und Malweise |
| [nest.png](szenen/nest.png) | [prompt-nest.txt](szenen/prompt-nest.txt) | dieselbe |
| [bogen.png](anzeigen/teile/bogen.png) | [prompt-bogen.txt](anzeigen/teile/prompt-bogen.txt) | `concept-art-titel/relikt.webp` für Material und Malweise, `concept-art-titel/zeichen-11.png` für die Idee des Zeichens |
| [rahmen.png](anzeigen/teile/rahmen.png) | [prompt-rahmen.txt](anzeigen/teile/prompt-rahmen.txt) | `bogen.png` für Material und Malweise |

Die Einzelteile daneben haben [schneiden.py](anzeigen/teile/schneiden.py) und [rahmen-schneiden.py](anzeigen/teile/rahmen-schneiden.py) ausgeschnitten.

## Fremde Assets

| Datei | Herkunft | Lizenz | Zweck |
| --- | --- | --- | --- |
| [flamme.webp](anzeigen/teile/flamme.webp) | "SmallFlame01" aus [Free VFX image sequences & flipbooks](https://unity.com/blog/engine-platform/free-vfx-image-sequences-flipbooks), Unity Technologies, geladen am 2027-01-01, in WebP umgewandelt | CC0 1.0 | Flamme in Zeichen und Laterne |

## Schriften und Bibliotheken

Schriften mit Quelle und Lizenz: [lizenzen.md](schriften/lizenzen.md). Die Entwürfe nutzen keine fremden Bibliotheken.
