# Wenn der Platz knapp wird

Hinweis des Users vom 2027-01-01: [Video Games Could Be Tiny. Why Aren't They?](https://youtu.be/VRZ3H_FWwxI) von Worlds In Motion. Gelesen wurden Beschreibung und Untertitel.

## Worum es geht

Das Spiel .kkrieger passt in 97 KB. Es speichert keine Bilder, Modelle und Töne, sondern nur die Anleitung dafür. Beim Start wird alles berechnet, immer mit demselben Ergebnis. Der Preis laut Video: lange Ladezeit, viel Arbeitsspeicher, Ruckler bei Berechnung im laufenden Spiel und mühsames Arbeiten.

Für uns passt die Idee besonders gut bei Oberflächen und Tönen. Viele davon entstehen schon aus unseren eigenen Skripten, wir speichern bisher nur das Ergebnis.

## Grenzen

- ZIP höchstens 512 MiB, entpackt höchstens 2 GiB, höchstens 10.000 Dateien, kein Nachladen aus dem Netz ([Regeln](../../docs/rules.md)). Der interne Test schlägt über 480 MB an.
- Ladezeit und 60 Bilder pro Sekunde gehen vor. Der User will die Qualität der Modelle halten oder erhöhen.

## Reihenfolge

Zuerst das gepackte Spiel messen, getrennt nach Welt, Pflanzen, Figuren, Ton und Programm. Dann nur so weit gehen wie nötig.

| Stufe | Maßnahme | Erwartung | Risiko |
| --- | --- | --- | --- |
| 1 | Ungenutzte Dateien, Testinhalte und Engine-Zusätze aus dem Paket werfen, Kompression prüfen | unbekannt, oft viel | gering |
| 2 | Doppelte Bilder zusammenlegen, Masken statt eigener Bilder, Farben über Materialwerte | groß bei Rüstungen und Figuren | gering |
| 3 | Muster im Material berechnen statt als Bild speichern: Rost, Schmutz, Moos, Rinde, Stoffgewebe, Risse. Die Rinde der zehn Baumarten macht das schon teilweise (`Rinde.hlsl`) | groß bei Welt und Pflanzen | mehr Rechenarbeit pro Bild, deshalb messen |
| 4 | Bilder einmal beim Start berechnen und im Grafikspeicher halten | groß | längerer Start, mehr Speicher, mehr Testaufwand |
| 5 | Geräusche im Spiel erzeugen oder aus wenigen Grundtönen verändern | mittel | Klang muss gleich gut bleiben |
| 6 | Bäume und Bauteile aus kleinen Teilen beim Laden zusammensetzen, das machen wir schon. Weitere Varianten nur über Drehung, Größe und Farbe | mittel | gering |
| 7 | Modelle erst beim Start berechnen | klein im Vergleich zu Bildern | hoch, nur im Notfall |

Nicht übernehmen: Bedingungen aus dem fertigen Programm schneiden. Dabei ging in .kkrieger laut Video eine Spielfunktion verloren.

## Was ab jetzt gilt

- Skripte, die Bilder oder Töne erzeugen, bleiben im Repo und liefern bei gleicher Eingabe dasselbe Ergebnis. Dann ist Stufe 4 später möglich.
- Neue Oberflächen zuerst aus gemeinsamen Grundmaterialien und Masken bauen, eigene Bilder nur, wo man es aus der Nähe sieht.
- Der Messbericht von Bau und Test nennt die zwanzig größten Dateien im Paket.
