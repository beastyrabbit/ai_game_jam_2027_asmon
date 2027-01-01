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
