# Karte · Werkzeuge und Quellen

1. Januar 2027

- Claude Opus 5.6 in Claude Code hat vor der Übergabe die Projektunterlagen, die Weltbilder, den Stand der Technik und das Lauftempo gesichtet. Keine Kartendateien oder Modelle aus diesem Durchgang.
- OpenAI Codex (gpt-6.3-astra) hat die Aufteilung entworfen, den Grundriss mit den Quests abgeglichen, beide SVG-Pläne gezeichnet, Maße, Laufwege und Sicht geprüft sowie die Teileliste und die Änderungen an Welt und Räumen geschrieben. Python für die Zeichnung und Rechnungen, T3 für die Vorschau.
- Eigene Vorlagen aus [Concept Art Welt](../concept-art-welt/entscheidungen.md), Bilder 02, 03, 07, 10, 14 und 17. Eigener Grundriss aus dem Zweig jam/welt, Stand aecf994, Dateien graybox_layout.py und graybox.json. Beide Vorarbeiten sind in den jeweiligen Bereichen erfasst.
- Keine neuen Bildanfragen, keine fremden Karten, Modelle, Texturen oder Schriften eingebunden. Die freien Quellen in der Teileliste sind Möglichkeiten für die spätere Auswahl. Für übernommene Dateien gilt die [Einzelprüfung](../concept-art-welt/freie-modelle.md).

## Spielerkarte und Minimap · erste Fassung

- OpenAI Codex (gpt-6.3-astra) hat die Ebenen der Karte, die Küsten von Clemency, die Insel und ihre Verbindungen entworfen, die interaktive Vorschau mit HTML, SVG und JavaScript geschrieben und mit T3 geprüft. Die Lage der Demo, das Dachpanorama und die beiden Formen der Minimap stammen aus den eigenen Entwürfen für Welt und Interface.
- Keine zusätzlichen Bildmodelle, Drittanbieterdateien, Bibliotheken oder Schriften eingebunden.

## Spielerkarte und Minimap · gemalter Atlas vom 01.01.2027 (verworfen)

- OpenAI Codex (gpt-6.3-astra) hat die in [Clemency](clemency.md) genannten Vergleichsbeispiele zu WoW, Guild Wars, Guild Wars 2, Silver Palace und Final Fantasy XIV gesichtet, die eigene Kartenvorlage aufbereitet, die Bildanfrage geschrieben und die Vorschau samt Bedienung und Nahkarten überarbeitet. T3 für die Prüfung der Ansichten und Interaktionen. Keine Spielgrafik aus diesen Quellen übernommen oder an ein Bildmodell übermittelt.
- GPT Image über CLIProxyAPI, gpt-image-2.6-sunburst, eine Anfrage für ein neues Atlasblatt, Ergebnis 1860 × 846 Pixel. [Vollständiger Prompt](verworfen/atlas.txt), eigene [Lagevorlage](verworfen/atlas-vorlage.webp) aus der ersten Kartenfassung und eigenes [Sumpfpanorama](../concept-art-welt/17-sumpfland.webp). Das Blatt wurde in [Insel](verworfen/insel.webp) und [Region](verworfen/lenience.webp) getrennt, auf die Ankerpunkte ausgerichtet und als WebP gespeichert.
- Planetenrelief und Nahkarten entstanden rechnerisch mit Python, Pillow, NumPy und SciPy. Diese Werkzeuge werden nicht ins Spiel eingebunden. Für die Kampfvorschau werden die bereits erfassten eigenen Bilder [Dschungel](../interface/szenen/dschungel.png) und [Nest](../interface/szenen/nest.png) verwendet.
- Bereits im Projekt erfasste Schriften aus dem Interface, jeweils SIL Open Font License 1.1. [Marcellus](../interface/schriften/marcellus/OFL.txt) für die Ortsnamen und [Libre Franklin](../interface/schriften/libre-franklin/OFL.txt) für die Bedienung. [Quellen und Rechtehinweise](../interface/schriften/lizenzen.md). Keine neuen fremden Assets.

## Draufsicht und stufenloser Zoom · 01.01.2027

- OpenAI Codex (gpt-6.3-astra) hat die Geometrie aus dem eigenen Spiel und dem Weltbau verglichen, die senkrechte Projektion mit Python, NumPy, Pillow und SciPy erstellt und die HTML-Vorschau mit dem Mausrad-Zoom und gemeinsamem Kartenausschnitt umgesetzt. T3 für die Prüfung. [Datenstand und Verfahren](clemency.md).
- Nur die Umrisse der früheren Planung und die beiden bereits erfassten Schriften werden weiterverwendet. Keine neue Bildanfrage. Die verworfenen Illustrationen, künstlichen Wege und Kampfbilder sind kein Teil der aktuellen Karte.

- OpenAI Codex (gpt-6.3-astra) hat aus demselben Rohbau getrennte Draufsichten für außen, Halle und Nest erstellt und den automatischen Wechsel nach dem Standort der Figur in der Vorschau geprüft. Keine zusätzlichen Bildmodelle oder fremden Quellen.
- OpenAI Codex (gpt-6.3-astra) hat die Zuordnung der Böden und Rampen in [ebenen.json](ebenen.json) ergänzt und die drei Aufnahmen mit dem Spielgrundriss bei 7af159a erneut erzeugt und verglichen.
