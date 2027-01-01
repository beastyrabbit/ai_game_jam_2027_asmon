# Schriften im Interface

Stand 2027-01-01. Alle Schriften stehen unter der SIL Open Font License 1.1. Sie erlaubt das Einbetten in Spiele und den Verkauf des Spiels, verlangt aber, dass Urheberhinweis und Lizenztext mitgeliefert werden. Der Lizenztext liegt je Schrift als `OFL.txt` im Ordner.

Geladen am 2027-01-01 aus dem offiziellen Google-Fonts-Repository auf GitHub.

| Schrift | Quelle | Lizenz | Verwendung |
| --- | --- | --- | --- |
| Martian Mono (variabel, Breite und Stärke) | <https://github.com/google/fonts/tree/main/ofl/martianmono> | SIL OFL 1.1, © 2021 The Martian Mono Project Authors | Richtung A, Service Plate: alles |
| Rokkitt (variabel, Stärke) | <https://github.com/google/fonts/tree/main/ofl/rokkitt> | SIL OFL 1.1, © 2016 The Rokkit Project Authors | Richtung B, Standing Orders: Namen, Zahlen, Tasten |
| Libre Franklin (variabel, Stärke) | <https://github.com/google/fonts/tree/main/ofl/librefranklin> | SIL OFL 1.1, © 2020 The Libre Franklin Project Authors | Richtung B: Fließtext, Chat, Quests, Untertitel |
| Marcellus Regular | <https://github.com/google/fonts/tree/main/ofl/marcellus> | SIL OFL 1.1, © 2012 Brian J. Bonislawsky (Astigmatic), reservierter Schriftname "Marcellus" | Richtung C, Brass Sight: Namen von Zielen, Waffen, Gebieten |
| Alegreya Sans Medium und Bold | <https://github.com/google/fonts/tree/main/ofl/alegreyasans> | SIL OFL 1.1, © 2013 The Alegreya Sans Project Authors | Richtung C: Text und alle Ziffern |
| Noto Sans (Kyrillisch) und Noto Sans Thai | <https://github.com/google/fonts/tree/main/ofl/notosans>, <https://github.com/google/fonts/tree/main/ofl/notosansthai> | SIL OFL 1.1, The Noto Project Authors | Menüs auf Russisch, Ukrainisch, Thai |
| Noto Sans SC, TC, JP, KR | <https://github.com/google/fonts/tree/main/ofl/notosanssc> und Nachbarordner | SIL OFL 1.1, © 2014-2021 Adobe, reservierter Schriftname "Source" | Menüs auf Chinesisch, Japanisch, Koreanisch |

## Dateien

- Im Ordner `noto/` liegen nur kleine Teilmengen für die Menü-Vorschau, geladen über Google Fonts mit `menue/schriften-holen.mjs`. Dort liegen auch zwei Teilmengen von Rokkitt und Libre Franklin mit erweiterten Buchstaben, zum Beispiel für Polnisch und Tschechisch.
- Die `.ttf` sind die unveränderten Originale. Sie sind für Unreal gedacht.
- Die `*-latin.woff2` sind daraus erzeugte Teilmengen für die HTML-Vorschau: Basis-Latein, Latin-1 und ein paar Satzzeichen. Erzeugt mit fontTools (`pyftsubset`).
- Marcellus hat einen reservierten Schriftnamen. Eine veränderte Fassung dürfte diesen Namen nicht tragen. Deshalb gibt es von Marcellus keine Teilmenge, die Vorschau bettet das Original ein.

## Ziffern und verwechselbare Zeichen

Geprüft an einem Probebild mit `Il1 0O 8B 5S 1234567890`.

| Schrift | Ziffern gleich breit | I, l, 1 | 0 und O |
| --- | --- | --- | --- |
| Martian Mono | Ja, von Haus aus | Klar unterscheidbar | Klar, die Null hat einen Schrägstrich |
| Rokkitt | Nein. Das Interface setzt jede Ziffer in ein gleich breites Feld | Klar, durch die Serifen | Die Null ist schmaler, der Unterschied ist klein |
| Libre Franklin | Nein. Wird nicht für laufende Zahlen benutzt | Großes I und kleines l sind gleich | Klein |
| Marcellus | Nein. Wird nicht für Zahlen benutzt | I und l sehr ähnlich | O ist deutlich runder |
| Alegreya Sans | Ja, über das Merkmal `tnum` | I und l ähnlich, die 1 ist klar | Die Null ist deutlich schmaler |

Für Unreal heißt das: In Richtung B braucht jede laufende Zahl feste Ziffernbreite (in UMG: Monospacing an der Schrift), in Richtung C muss `tnum` erhalten bleiben oder ebenfalls feste Breite gesetzt werden.

## Nicht verwendet

Big Shoulders Stencil war für Richtung B geplant und wurde verworfen: Bei 18 bis 24 Pixeln zerfallen die Buchstaben durch die Schablonenstege. Die Dateien sind wieder gelöscht.
