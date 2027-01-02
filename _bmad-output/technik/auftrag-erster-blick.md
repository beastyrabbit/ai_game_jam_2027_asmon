# Auftrag EB1: Der erste Blick ins Spiel, ohne den Bau-PC

Bisher hat niemand das Spiel mit echten Modellen gesehen. Der Bau-PC ist belegt, aber der zweite Rechner kann Unreal 5.8 und baut den Code schon fehlerfrei. **Ziel sind echte Bilder aus dem laufenden Spiel**, damit der User endlich etwas sieht und wir Fehler finden, die kein Test zeigt.

Basis: `jam/spiel` 01528df, der achte gemeinsame Stand. 216 von 219 Tests grün, zwei rote liegen nur an Unreal 5.8, einer an fehlenden Modellen.

## Schritte

1. **Importieren:** die Modelle aus `game/tools/import_manifest.json` mit `game/tools/import_models.py`, ohne Fenster. Zuerst das Kleinste, was H1 braucht: Landezone, Spielfigur, Gewehr, Läufer. Dann der Rest von H1 und H2. Was 5.8 anders macht als 5.9, nur in der Arbeitskopie anpassen und aufschreiben.
2. **Starten und Bilder machen:** das Spiel ohne sichtbares Fenster, aber mit echter Grafik (`-RenderOffscreen`), Autopilot oder feste Kamerapunkte. Acht Bilder in 1920 × 1080: Landezone beim Start, Blick über die Schulter mit Gewehr, erster Läufer in 5 m, Vorplatz am Nordtor, Innenhof von H2 bei Kampf, The Porter, Werkstatt oder Hof am Tag, Hof bei Nacht. Dazu HUD und ein Gespräch.
3. **Ansehen wie ein Spieler:** Was fehlt, schwebt, ist zu dunkel, riesig, winzig, grau oder falsch gedreht? Liste nach Wirkung sortiert, je mit Bild, Ort und vermuteter Ursache.
4. Offensichtliche Fehler in Code und Daten beheben, je Ursache ein kleiner Commit auf `jam/erster-blick`. Keine neuen Funktionen, Schießgefühl 7f5a804 nicht anfassen. Fehlerhafte Modelle nur melden.
5. Nebenbei messen: Bilder pro Sekunde je Ort und Größe der importierten Inhalte. Das sind nur Anhaltspunkte, es ist nicht der Zielrechner.

Lieber nach dem ersten Bild sofort melden als am Ende mit allen acht.

## Regeln

- Kein Fenster, niedrige Priorität, höchstens drei Kompilierprozesse, nur eine Unreal-Instanz. Vor jedem Start prüfen, ob schon eine läuft.
- **Der User installiert dort vielleicht gerade Zusatzdaten für Unreal.** Ändert sich etwas im Engine-Ordner oder meldet der Launcher eine Installation, nichts starten und warten.
- Importierte Dateien und Arbeitskopie bleiben außerhalb des Repos. Ins Repo kommen nur Korrekturen, Bericht und verkleinerte Bilder.
- Ersetzt den Bau mit 5.9 nicht.
