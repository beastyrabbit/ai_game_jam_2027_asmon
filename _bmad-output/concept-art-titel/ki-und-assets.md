# KI und Assets · 01.01.2027

- T3 Code mit OpenAI Codex (gpt-6.3-astra), eine Konzeptrunde für Bildideen, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für einen Bildbogen mit vier Titelmotiven ohne Schriftzug. [Genauer Wortlaut](prompt.txt). Angefordert mit 3072 × 1728 Pixeln, Qualität high, PNG, n=1.
- Keine fremden Vorlagen, Schriften oder sonstigen Drittinhalte eingebunden.
- Geliefert wurde ein Bogen mit vier Motiven. Mit GdkPixbuf getrennt, je fünf Pixel Rand entfernt und als vier JPEGs mit 826 × 460 Pixeln gespeichert. Alle vier einzeln geprüft.

## Zweite Runde

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Motivideen, Bildanweisung und Sichtprüfung.
- CLIProxyAPI mit gpt-image-2, eine freigegebene Anfrage für einen Bogen mit zwei Titelbildern und zwei Logo-Collagen. [Bildanweisung](prompt-02.txt), n=1, 3072 × 1728 angefordert, Qualität high, PNG. Keine fremden Assets.
Geliefert wurden 1261 × 1247 Pixel. GdkPixbuf und libwebp für zwei vollständige Plakate, zwei Breitbildausschnitte (628 × 353) und zwei Collagen mit insgesamt 13 Zeichen. Alle sind Konzeptentwürfe.

## Dritte Runde · Gesamtspiel

- OpenAI Codex (gpt-6.3-astra) in T3 Code für vier Titelideen, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für vier Titelmotive auf einem Bildbogen. [Bildanweisung](prompt-03.txt), n=1, 2048 × 1152 angefordert, Qualität high, PNG. Keine fremden Assets.
Geliefert wurden 1672 × 941 Pixel. Mit GdkPixbuf und libwebp als vier einzeln geprüfte WebP-Entwürfe mit je 828 × 462 Pixeln gespeichert.

## Vierte Runde · Logo-Skizzen

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Ideen, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für zwei Skizzenblätter auf einem Bogen. [Bildanweisung](prompt-04.txt), n=1, 2048 × 1536 angefordert, Qualität high, PNG. Keine fremden Assets.
Geliefert wurden 1536 × 1024 Pixel. Mit GdkPixbuf und libwebp in zwei geprüfte WebP-Blätter mit je 760 × 1016 Pixeln und sechs Skizzen aufgeteilt.

## Fünfte Runde · Abzeichen

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Motivideen, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für zwei Skizzenblätter auf einem Bogen. [Bildanweisung](prompt-05.txt), n=1, 1536 × 1024 angefordert, Qualität high, PNG. Keine fremden Assets.
Geliefert wurden 1536 × 1024 Pixel. Mit GdkPixbuf und libwebp in zwei geprüfte WebP-Blätter mit je 760 × 1016 Pixeln und sechs Skizzen aufgeteilt.

## Sechste Runde · Kombinationen

- OpenAI Codex (gpt-6.3-astra) in T3 Code für die Kombination der ausgewählten Motive, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für zwei Skizzenblätter auf einem Bogen. [Bildanweisung](prompt-06.txt), n=1, 1536 × 1024 angefordert, Qualität high, PNG. Keine fremden Assets.
Geliefert wurden 1536 × 1024 Pixel. Mit GdkPixbuf und libwebp in zwei geprüfte WebP-Blätter mit je 760 × 1016 Pixeln und sechs Skizzen aufgeteilt.

## Siebte Runde · Vereinfachung von E3

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Varianten, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für ein Vergleichsblatt mit sechs Varianten. [Bildanweisung](prompt-07.txt), n=1, 1536 × 1024 angefordert, Qualität high, PNG. E3 aus der eigenen sechsten Runde als textlich beschriebene Grundlage. Keine fremden Assets.
Geliefert wurden 1536 × 1024 Pixel mit Transparenz. GdkPixbuf für die geprüften Ansichten auf Weiß mit 960 und 144 Pixeln Breite. Die kleine Ansicht zeigt je 48 × 48 Pixel pro Feld.

## Achte Runde · Zeichenfamilie

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Recherche, Motivideen, Bildanweisung und Prüfung. Die in den Entscheidungen verlinkten Beschreibungen dienen nur der Recherche.
- CLIProxyAPI mit gpt-image-2, eine Anfrage für ein Blatt mit sechs Konzepten. [Bildanweisung](prompt-08.txt), n=1, 1536 × 1024 angefordert, Qualität high, PNG. Eigene Variante 3 textlich beschrieben. Keine fremden Assets eingebunden.
Geliefert wurden 1536 × 1024 Pixel. Vergleichsblatt auf Weiß mit GdkPixbuf verkleinert. uniform-03.png ist ein transparenter Ausschnitt aus dem eigenen Bogen 07, vergleich.png seine Ansicht auf Weiß.

## Neue Logoauswahl · 20 Konzepte

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Entwurfsvarianten, Bildanweisung und Qualitätsvergleich.
- CLIProxyAPI über cpa_generate_26.py mit gpt-image-2.6-sunburst, eine Anfrage für ein Blatt mit 20 Konzepten, n=1, 1600 × 1280 angefordert, Qualität high, PNG. [Bildanweisung](prompt-10.txt). Keine fremden Assets.
- Der vorher vorbereitete Titelbildvergleich (prompt-09.txt) war nur eine lokale Konfigurationsprüfung ohne Bildgenerierung.
Geliefert wurden 1402 × 1122 Pixel als transparentes PNG mit 20 separaten Zeichen. Alle im Raster und auf Weiß geprüft. Vergleich im Chat mit dem Uniformzeichen aus Runde 7.

## Schriftstudie · Reklame und Entwurf 11

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Konzeption, Bildanweisung und Prüfung. GdkPixbuf für den Ausschnitt referenz-11.png aus konzepte-20.png.
- CLIProxyAPI über cpa_generate.py mit gpt-image-2.6-sunburst. Eine Anfrage für sechs Schriftzüge auf einem Blatt, n=1, 1280 × 1440 angefordert, Qualität high, PNG. [Bildanweisung](prompt-11.txt). Eigene Vorlagen in Reihenfolge [Entwurf 11](referenz-11.png) und [Reklame](blindstudie/01-reklame.webp). Keine externen Schriften oder fremden Assets.
Geliefert wurden 1536 × 1024 Pixel. Alle sechs Schriftzüge wurden geprüft. Bei den verbundenen Schreibschriften ist der Abstand zwischen Down und Comes knapp.

## Schriftstudie · Stahl

- OpenAI Codex (gpt-6.3-astra) in T3 Code für die Entwürfe, Bildanweisung und Prüfung.
- CLIProxyAPI über cpa_generate.py mit gpt-image-2.6-sunburst, eine Anfrage für sechs Schriftzüge auf einem Blatt, n=1, 1536 × 1024 angefordert, Qualität high, PNG. [Bildanweisung](prompt-12.txt). Keine fremden Assets oder Schriften.
Geliefert wurden 1774 × 887 Pixel. Alle sechs Motive geprüft und den Bogen mit libwebp in Originalgröße als stahl.webp gespeichert.
Aus stahl.webp mit GdkPixbuf den Favoriten stahl-1.png ausgeschnitten und stahl-1-klein.png mit 200 Pixeln Breite zum Vergleich erstellt. Keine neue Generierung.

## Kombinationen mit Zeichen 11

OpenAI Codex (gpt-6.3-astra) für Anordnung, Montage und Prüfung. Sechs WebP-Bilder (paar-1 bis paar-6, jeweils 1100 × 550 Pixel) mit Python und Pillow aus stahl-1.png und Zeichen 11 aus konzepte-20.png zusammengestellt. Helle Variante auf dunklem Hintergrund. Keine neue Bildgenerierung oder fremden Assets.

## Titelbild in Öl

- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py, eine Anfrage für ein Einzelmotiv, high, 1920 × 1088 angefordert, 1672 × 941 geliefert. [Prompt](prompt-13.txt), eigene Vorlage gesamt-1.webp. Gespeichert als oel.webp.
- OpenAI Codex (gpt-6.3-astra) und Pillow für vier transparente Schriftstudien aus stahl-1.png und Zeichen 11 aus konzepte-20.png sowie vier Montagen auf dem gleichen Hintergrund. Keine fremden Assets.

## Freie Logoentwürfe und Lichtstudie

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Konzeption, Bildanweisung und Prüfung.
- CLIProxyAPI über cpa_generate.py mit gpt-image-2.6-sunburst, eine Anfrage für einen Bogen mit Gemälde und Logoideen, n=1, 1536 × 1536 angefordert, Qualität high, PNG. [Bildanweisung](prompt-14.txt). Nur das eigene oel.webp als Bildvorlage für den Soldaten. Keine fremden Assets.
Geliefert wurden 1254 × 1254 Pixel. Mit Pillow in licht.webp und titel-frei.webp (je 1254 × 627) getrennt und beide geprüft. Das Zweibein ist ausgeklappt. Der Verlauf der Gurtglieder und der Abzug sind nicht eindeutig erkennbar.

## Logo-Paare und Infanterist

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Konzeption, Bildanweisung und Prüfung.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py, eine Anfrage für ein Blatt mit Gemälde und vier Logo-Paaren. [Bildanweisung](prompt-15.txt), n=1, high, 1536 × 1536 angefordert, PNG. Keine fremden Assets.
Geliefert wurden 1254 × 1254 Pixel. Mit Pillow in infanterist.webp und vier separate Paare aus Bildzeichen und Schriftzug geteilt. Zusätzliche 32-Pixel-Ansichten und paare.png geprüft. Die lange Waffe ist eine Konzeptskizze, die Bedienung am hinteren Griff ist unklar.

## 20 Paare und kürzerer Lauf

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Konzeption, Prüfung und lokale Montage mit Pillow aus infanterist.webp zu infanterist-kurz.webp. Keine erneute Generierung des Soldaten.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py. Eine Anfrage für einen Bogen mit 20 Logo-Paaren. [Bildanweisung](prompt-16.txt), n=1, high, 1152 × 1536 angefordert. Keine fremden Assets.
Gelieferte PNG-Abmessungen 1086 x 1448

## DCH und Flotte

- OpenAI Codex (gpt-6.3-astra) in T3 Code und Pillow für Bildmontage, Entwurf und Prüfung. flotte.webp kombiniert die eigenen Bilder infanterist-kurz.webp und licht.webp mit lokal bearbeiteter Laufform und Licht.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py, eine Anfrage für 20 DCH-Paare. [Bildanweisung](prompt-17.txt), [eigene Vorlagen](vorlagen-dch.png) aus paare-20.png. n=1, high, 1152 × 1536 angefordert, 1086 × 1448 als PNG erhalten. Keine fremden Assets.

## Korrektur der Erkennungsmarke

OpenAI Codex (gpt-6.3-astra) für die SVG-Zeichnung mit eigenen Buchstabenpfaden, librsvg und Pillow für PNG-Ausgabe, Montage mit dem Schriftzug aus dch-20.png und Vergleich bei 144, 88, 48 und 32 Pixeln. Keine Bildmodell-Anfrage, keine fremden Assets.

## Raue Erkennungsmarken

- OpenAI Codex (gpt-6.3-astra) in T3 Code für Konzeption, Bildanweisung und Prüfung. Pillow für den Ausschnitt marke-vorlage.png aus dem eigenen Bogen dch-20.png.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py. Eine Anfrage für einen Vergleichsbogen mit sechs Marken. [Bildanweisung](prompt-18.txt). n=1, high, 1536 × 1024 angefordert. Keine fremden Assets.
Geliefert wurden 1536 × 1024 Pixel mit Transparenz. Mit Pillow als marken-rough.webp gespeichert. Sechs Ansichten mit 32 Pixeln Breite und Wortmarke aus dch-paar.png für den Vergleich auf hellem Grund geprüft.

## Kintsugi

- OpenAI Codex (gpt-6.3-astra) in T3 Code und Pillow für die direkte Überarbeitung der alten Nummer 2 (original-gold.png), Farbkorrektur und Prüfung.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py, eine Anfrage für sechs Varianten. [Bildanweisung](prompt-19.txt), eigene Referenz marke-vorlage.png, n=1, high, 1536 × 1024 angefordert und geliefert. kintsugi.png ist auf 1536 × 860 beschnitten und außerhalb der Goldtöne entsättigt. Keine fremden Assets.

## Stahl und Goldadern

OpenAI Codex (gpt-6.3-astra) und Pillow für sechs lokale Bildbearbeitungen auf Basis von Kintsugi 4 aus kintsugi.png. Einheitliche Kontur, beschädigte Kanten und verzweigte Goldnähte gezeichnet. Transparente Dateien stahl-dch-1.webp bis stahl-dch-6.webp und Vergleich stahl-dch.webp. Keine neue Modellanfrage, keine fremden Assets.

## Doppelmarke, Missionspatch und Bildzeichen

- OpenAI Codex (gpt-6.3-astra) und Pillow für die intakte Variante, Kugelketten, Titelmontage, Freistellung und Größenprüfung. Eigene Vorlagen aus flotte.webp, wortmarke-2.png, stahl-dch-5.webp und kintsugi.png.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py, eine Anfrage für vier Patch- und vier Symbolideen auf einem Blatt. [Bildanweisung](prompt-20.txt), n=1, high, 1792 × 896 angefordert, 1774 × 887 geliefert. Transparente Exporte clemency-1 bis 4 (WebP) und symbol-1 bis 4 (PNG, 432 und 32 Pixel). Keine fremden Assets.

## Aufmarsch und Abzeichen

- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py, eine Anfrage für ein neues Titelgemälde. [Bildanweisung](prompt-21.txt), eigene Referenz flotte.webp. n=1, high, 1920 × 1088 angefordert, 1672 × 941 geliefert.
- OpenAI Codex (gpt-6.3-astra) und Pillow für Konzeption, Prüfung der Laufkanten, Licht, Montage mit titel-marken.png, Freistellen von Zeichen 11 aus konzepte-20.png und die eigenständige HTML-Ansicht der Erfolge mit eigenen Patches. Keine fremden Assets.

## Waffenstudie · Relikt

- OpenAI Codex (gpt-6.3-astra) für Konzept, Bildanweisung und Kontrolle.
- CLIProxyAPI mit gpt-image-2.6-sunburst über cpa_generate.py. Eine Anfrage für einen Entwurf mit der eigenen Vorlage aufmarsch.webp. [Bildanweisung](prompt-22.txt), n=1, high, 1920 × 1088 angefordert. Keine fremden Assets.
Geliefert wurden 1672 × 941 Pixel. Die Laufachse wurde mit Hilfslinien geprüft, der Schriftzug mit Pillow höher gesetzt. relikt.webp ohne Schrift, relikt-dch.webp mit Schrift. Der Abzug ist teilweise verdeckt.

Die zusätzliche unabhängige Konzeptstudie mit Codex und GPT Image 2.6 Sunburst ist in [blindstudie/ki-und-assets.md](blindstudie/ki-und-assets.md) erfasst.
