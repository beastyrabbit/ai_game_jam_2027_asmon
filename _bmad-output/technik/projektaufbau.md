# Projektaufbau

Stand 2027-01-01. Plan für das Unreal-Projekt, noch nicht ausprobiert. Die Testszene prüft ihn, danach geht er an den Implementierungs-Thread.

## Kurzfassung

- **Logik und Zahlen sind Text**, Karten und Modelle sind binär. Je mehr Text, desto besser arbeiten mehrere Agents gleichzeitig.
- **Das öffentliche Repo bekommt nur eigene Inhalte.** Engine, Epic-Beispiele und gekaufte Inhalte bleiben draußen.
- **Binärdateien laufen über Git LFS**, Rohdaten und Zwischenstände bleiben außerhalb.
- **Jede Binärdatei hat zu jeder Zeit nur einen Bearbeiter.**
- **Gebaut wird auf dem Windows-PC**, gestartet von uns und nie automatisch durch Fremde.

## Ordner

```text
game/
  Game.uproject
  Config/               Einstellungen (Text)
  Source/
    Game/               Spiel und Server (C++, Text)
    GameEditor/         Werkzeuge, die Inhalte aus Text erzeugen
    GameTests/          automatische Tests
  Data/                 Gegner, Waffen, Angriffe, Quests, Beute (JSON, Text)
  Plugins/              fremde Zusatzpakete mit Lizenzdatei
  Content/
    Core/               Spieler, Kamera, gemeinsame Materialien
    Weapons/<Waffe>/
    Enemies/<Familie>/<Koerper>/
    World/Kit/          Baukasten für die Karte
    World/TheLenience/  Karte, je Objekt eine eigene Datei
      SoftLanding/  PostRelief/  UnderRelief/
      GratitudeRoad/  RestfulMire/  MountCourtesy/
    UI/  Audio/  FX/
art-source/             Blender-Dateien der fertigen Modelle
tools/                  Bau-, Prüf- und Importskripte
```

Rohfassungen aus Generatoren, Gebautes und Zwischendateien (`Binaries`, `Intermediate`, `Saved`, `DerivedDataCache`) kommen nicht ins Repo.

## Was ist Text, was ist binär?

| Inhalt | Form | Regel |
| --- | --- | --- |
| Spielregeln, Mob-Verhalten, Waffen, Bosse, Server | C++ | Keine Logik in Blueprints |
| Gegnerarten, Angriffsmuster, Waffenwerte, Skilltree, Quests | JSON in `Data/` | Ein Import erzeugt daraus die Unreal-Daten und prüft sie |
| Blueprints | binär | Nur dünne Hüllen: Modell, Ton und Effekt an eine C++-Klasse hängen |
| Oberfläche | C++ für Verhalten, binär für Aussehen | Ein Bearbeiter je Element |
| Karte | binär, [eine Datei je Objekt](https://dev.epicgames.com/documentation/unreal-engine/one-file-per-actor-in-unreal-engine) | Ein Bearbeiter je Gebiet |
| Modelle, Bilder, Animationen, Ton | binär | Entstehen aus `art-source` über Importskripte und lassen sich neu erzeugen |

## Mehrere Agents gleichzeitig

1. Jeder Agent arbeitet im eigenen Worktree und auf eigenem Branch.
2. Text darf jeder ändern. Git führt das zusammen.
3. **Binärdateien sind vergeben, bevor jemand sie öffnet.** Eine Liste im Repo nennt je Ordner den zuständigen Thread. Zusätzlich sperrt Git LFS Dateien mit `lockable`, sodass sie ohne Sperre schreibgeschützt sind.
4. **Karte:** Ein Thread je Gebiet, mit den Namen aus dem Spieldesign. Zuerst Soft Landing, Post Relief und Under Relief, später Gratitude Road, The Restful Mire und Mount Courtesy. Gelände, Licht und Einstellungen der ganzen Karte gehören nur dem Welt-Thread.
5. Gegner und Quests werden nicht von Hand in die Karte gesetzt. Sie stehen als Orte in `Data/` und erscheinen beim Start.
6. Bei einem Konflikt in einer Binärdatei gewinnt eine Seite ganz. Die andere wiederholt ihre Änderung, am besten über ihr Skript.
7. Nur ein Unreal-Editor je Arbeitsordner. Modelle und Karten entstehen nacheinander, Code und Daten parallel.
8. Vor dem Zusammenführen muss der Bau mit Tests grün sein.

## Git LFS und Speicherplatz

GitHub enthält kostenlos [10 GiB Speicher und 10 GiB Datenverkehr im Monat](https://docs.github.com/en/billing/concepts/product-billing/git-lfs). Beides zählt immer beim Besitzer, **auch wenn Fremde ein öffentliches Repo herunterladen**. Ist es aufgebraucht, sperrt GitHub LFS bis zum nächsten Monat. Jede neue Fassung einer Datei zählt voll.

| Regel | Warum |
| --- | --- |
| Fertige Inhalte im Repo zusammen höchstens 1,5 GB, mit allen Fassungen höchstens 6 GB | Abstand zur Grenze |
| Nur geprüfte Fassungen einchecken, keine Zwischenstände | Jede Fassung kostet |
| Bilder höchstens in 2K, einzelne Dateien höchstens 50 MB | Passt zum ZIP-Budget |
| Agents klonen ohne LFS-Inhalte und laden nur, was sie brauchen | Datenverkehr |
| Der Bau-PC behält seinen Ordner und holt nur Änderungen | Datenverkehr |
| Ausgabenlimit bei GitHub auf 0 lassen | Keine unerwarteten Kosten |
| Ein Skript meldet den Stand, ab 7 GiB wird gewarnt | Früh reagieren |

Reicht das nicht, kaufen wir Kontingent bei GitHub dazu oder legen Binärdateien auf einen eigenen, privaten Git-Server. Ein fremder LFS-Speicher hinter dem GitHub-Repo ist unsicher: GitHub prüft beim Hochladen, [ob die Dateien bei ihm liegen](https://github.blog/changelog/2019-06-26-git-lfs-integrity-check/).

## Was nicht ins öffentliche Repo darf

- Quellcode und Werkzeuge der Engine, auch keine Ausschnitte
- Inhalte von Epic: Lyra, Game Animation Sample, Starter-Inhalte
- gekaufte oder lizenzierte Inhalte, deren Lizenz die Weitergabe als Rohdatei nicht erlaubt
- Zugangsdaten, Serveradressen, Schlüssel, Namen und Aufbau privater Rechner

Solche Dateien liegen in `game/Content/External/` und `game/Plugins/External/`. Beide Ordner sind in `.gitignore`. Eine Textliste im Repo nennt Name, Version, Quelle und Lizenz, damit der Bau-PC sie holen kann und wir sie in der Jam-Einreichung angeben. Eine Prüfung vor jedem Commit blockiert Engine-Pfade, verbotene Ordner und zu große Dateien.

## Automatischer Bau

GitHub [rät davon ab](https://docs.github.com/en/actions/reference/security/secure-use), eigene Rechner als Bau-Maschine an öffentliche Repos zu hängen: Fremde könnten über einen Pull Request Code darauf ausführen. Deshalb gibt es auf dem Windows-PC **keinen GitHub-Runner**. Ein eigenes Skript holt nur unsere Branches und baut sie.

| Lauf | Wann | Inhalt |
| --- | --- | --- |
| Schnell | Je Branch auf Anforderung | C++ bauen, `Data/` prüfen, Tests ohne Bildschirm |
| Voll | Nach dem Zusammenführen, höchstens einer gleichzeitig | Inhalte aufbereiten, Spiel und Server packen, ZIP erzeugen |
| Abnahme | Vor jeder Veröffentlichung | Start auf frischem Windows ohne Installation, Konto und Internet, Bot-Lasttest |

Jeder volle Lauf meldet: Größe je Bereich gegen das [Budget](empfehlung.md#passt-alles-ins-zip), Zahl der Dateien im ZIP, Dauer und Fehler. Über 480 MB gilt er als fehlgeschlagen. Auf dem PC bleiben die letzten fünf Bauten, die Engine braucht zusätzlich mehrere hundert GB.

Der Bau läuft mit niedriger Priorität und lässt sich anhalten, wenn der Rechner gerade gebraucht wird.

## Version der Engine

**Unreal 5.9 statt 5.8.** Gründe:

- Ab 5.9 ist der [Quellcode öffentlich](https://dev.epicgames.com/documentation/unreal-engine/downloading-source-code-in-unreal-engine). Für 5.8 müssten Epic- und GitHub-Konto verknüpft sein, und das fehlt.
- 5.9 enthält das Zusatzpaket [Mass Characters](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes): Die wichtigsten Figuren werden voll übertragen, alle anderen sparsam. Genau das brauchen wir für viele Mobs. Es ist experimentell.

Nachteil: 5.9.0 ist erst seit dem 10. Dezember 2026 draußen, und eine erste Fehlerkorrektur haben wir noch nicht gefunden. Alle Rechner, die das Projekt öffnen, brauchen dieselbe Version. Das Zusatzpaket für Phasen ist bisher nur für 5.8 angegeben und muss unter 5.9 getestet werden. Nach dem Stichtag wechseln wir die Version nur noch für Fehlerkorrekturen.

## Was die Testszene davon prüft

1. Spiel und Server lassen sich mit einem Befehl bauen.
2. Ein Gegner entsteht allein aus einer Textdatei.
3. Zwei Agents ändern gleichzeitig zwei Gebiete derselben Karte, ohne Konflikt.
4. Ein frischer Klon ohne External-Ordner meldet verständlich, was fehlt.
5. Die Größenmeldung funktioniert.

Danach gehen Testergebnis, dieser Aufbau und alle Abweichungen an Main.
