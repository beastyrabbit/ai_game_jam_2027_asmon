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
