# Auftrag MH1: Fertige Gesichter und Körper mit MetaHuman

**Anlass, Urteil des Users am 2. Januar 2027:** Das selbst gebaute Gesicht von Tender Ovid gefällt nicht, die Haut der Spielfassung glänzt zu stark. Gewünscht sind fertige, hochwertige Gesichter, am liebsten ganze Körper, wie man sie aus Unreal kennt. **Eigene Menschenköpfe werden nicht weiter gebaut**, bis dieser Test entschieden ist. Gewand, Rüstungen, Waffen und Gegner bleiben eigene Modelle.

Die Werkzeuge liegen mit Unreal 5.8 schon auf dem zweiten Rechner. Der Test muss also nicht auf den Bau-PC warten. Figuren aus 5.8 sollen später in 5.9 weiterbenutzt werden, das ist zu belegen.

## Schritt 1: ohne Anmeldung und ohne Fenster

1. Eigenes leeres Testprojekt außerhalb des Repos. Nichts installieren, kein Editorfenster, niedrige Priorität, höchstens eine Unreal-Instanz gleichzeitig. Der Probebau hat Vorrang.
2. Welche Grunddaten und Vorlagen sind da? Was davon lässt sich über Python oder Kommandozeile steuern: Figur anlegen, Vorlage wählen, Gesicht, Hautton, Alter, Haare, Körper, Ausgabe?
3. Was davon braucht eine Anmeldung bei Epic oder deren Onlinedienst? Genau benennen, nicht umgehen.
4. Geht es ohne Anmeldung: eine erste Figur für Ovid und Bilder davon, aus 50 cm und 2 m, in gutem Licht, in Unreal gerendert.

## Schritt 2: nach dem Ja des Users

Ovid nach `concept-art-figuren/ovid-04.webp`: hager, über 50, dunklere Haut, kurzes graues Haar, müder, freundlicher Blick. Unser Gewand und die Krone darüber. Danach Garrity.

## Messen

- Kleinste brauchbare Ausgabe für das Spiel: Größe eines Kopfes und eines ganzen Körpers, gepackt. Was teilen sich mehrere Figuren, was kostet jede weitere? Ziel für alle Menschen zusammen: höchstens 60 MB. [Main, vorläufig]
- Passen Körper und Skelett zu unseren Bewegungen, oder nur Kopf und Hände auf unserem Körper?
- Mimik und Lippen für unsere Dialoge.

## Rechte

- Vor Gebrauch die aktuelle Lizenz lesen, mit Datum festhalten. Bisheriger Stand in `unreal-funktionen.md`, Abschnitt "Rechte und Nachweise".
- **Rohdaten der Figuren nie ins öffentliche Repo.** Nie an Bildmodelle, nie zum Trainieren oder Testen von KI. Ins Repo kommen nur Anleitung, Zahlen und die eigene Anbindung.
- Keine echten Personen als Vorbild, keine Fotos von Menschen hochladen.
- Im Jam als fremdes Werkzeug von Epic angeben.

## Ergebnis Schritt 1, 2. Januar 2027

Bericht: [metahuman-test.md](metahuman-test.md). Ohne Anmeldung entstehen nur graue Formen. Für Haut, Haare und Vorlagen fehlen die Grunddaten "MetaHuman Creator Core Data" (laut Bericht rund 16 GB Download, 35 GB auf der Platte). Gesichtsbewegung und Hauttexturen laufen über den Onlinedienst von Epic mit Anmeldung. Beides macht der User einmal selbst.

**Vorschlag von Main für den Bau:** Kopf und Hände von MetaHuman auf unserem eigenen Körper, denn alle Rüstungen, Waffen und Bewegungen sitzen schon auf unserem Skelett. Ganze Körper nur, wo es nötig ist und die Größe passt. Entschieden wird nach dem ersten Bild von Ovid.

**Bilder:** Epics Seiten widersprechen sich bei KI. Bis der User etwas anderes sagt, sehen sich Agenten die gerenderten Gesichter nicht an. Der User beurteilt sie selbst.
