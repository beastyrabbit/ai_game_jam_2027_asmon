# 3D-Modelle: KI-Werkzeuge und fremde Assets

## Läufer A1 · 1. Januar 2027

- **KI:** Claude Code (Claude Opus 5.6) in T3 Code schrieb die Python-Skripte für Form, Oberflächen, Skelett und Bewegungen, wertete die Vorschaubilder aus und verbesserte das Modell danach.
- **Werkzeuge ohne KI:** Blender 5.2.1 LTS mit dem mitgelieferten NumPy, FFmpeg für das Vorschauvideo.
- **Vorlagen:** eigene Concept Art des Projekts, `laeufer-c-02.webp`, `arten-02.webp` und die Ansichten in `3d/a1/`. Sie dienten nur zum Ansehen. Kein Bildausschnitt steckt in den Oberflächen.
- **Fremde Modelle, Bilder, Oberflächen, Animationen:** keine. Alle Bilder entstehen rechnerisch aus den Skripten.
- **Bezahlte Dienste und Bildanfragen:** keine.

## Sturmgewehr und Dienstpistole, Grundform · 1. Januar 2027

- **KI:** Claude Code (Claude Opus 5.6) schrieb die Skripte und prüfte die Vorschaubilder.
- **Vorlagen:** eigene Concept Art `trupp-06.png` und die Beschreibungen in `3d/sturmgewehr/` und `3d/dienstpistole/`. Keine echten Waffen als Vorlage, keine fremden Assets.

## Sturmgewehr und Dienstpistole, zweite Fassung · 1. Januar 2027

- **KI:** OpenAI Codex (gpt-6.3-astra) in T3 Code entwickelt die zweite Form, Oberflächen, Bewegungen und Exporte per Blender-Python und prüft die Ergebnisse.
- **Grundlage:** die eigenen ersten Waffenmodelle sowie die Projektbilder `trupp-06.png` und `relikt.webp`. Keine weiteren Bildanfragen für Waffen und keine fremden Assets.

## Spare · 1. Januar 2027

- **KI:** OpenAI Codex (gpt-6.3-astra) für Modellierung, Skelett, Oberflächen, Prüfbewegung und Export über Blender-Python.
- **Ansichten:** eine Bildanfrage über CLIProxyAPI mit `gpt-image-2.6-sunburst`, ein Bild. Eigener Ausschnitt aus `trupp-06.png` in `3d/spare/vorlage.webp`, Eingabe in `spare-prompt.txt`, Ergebnis in `bilder/spare-vorlage.webp`. Als Zeichenvorlage verwendet.
- **Weitere Grundlagen:** eigener Waffenbildersatz und die eigenen Interface-Entwürfe. Keine fremden Assets oder Animationen. Die Knochenbezeichnungen orientieren sich an Unreal.
