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
