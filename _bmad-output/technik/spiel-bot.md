# Kurzanleitung: Spiel-Bot (Bau & Test)

Der Spiel-Bot (`OutpostPlaytestBot.*`) spielt **Down Comes Heaven** von H1 bis zum Abschluss von H9 über echte Eingaben durch `UOutpostInputRouter` (Laufen über NavMesh, Leiter klettern, Aufzug fahren, Zielen, Schießen, Nachladen, Ausweichen, Taste E, Gespräche inkl. Geste bei `H2-14`, Drohnen-Rettung nach Tod). **Kein Teleport, kein direkter Schaden, keine Questbefehle.** In `Shipping`-Builds ist der Bot vollständig ausgeschlossen.

## 1. Volltest H1–H9 (empfohlen für erste echte Messzahlen)

Ein Aufruf spielt H1 bis H9 allein mit **45 % Treffsicherheit** durch, prüft je **einen Tod und ein Speichern/Neuladen pro Quest** sowie **einmal Verlieren gegen The Porter und gegen Die Brutmutter**, schreibt den Bericht als JSON + Markdown und beendet das Spiel sauber. Bei einem Hänger bricht der Bot nach der Grenze ab, schreibt den Bericht und macht ein Bild (`.png`, sofern Grafik aktiv ist).

### Im gepackten Development-Spiel (mit Bild, für Hänger-Screenshot empfohlen)

```sh
Outpost.exe -windowed -ResX=1280 -ResY=720 -PlaytestBot -BotVariant=volltest -BotHitRate=0.45 -BotSeed=20270101 -BotAbortOnStuckSeconds=90 -BotQuitOnFinish -BotReport=Saved/PlaytestReports/volltest.json
```

### Im gepackten Development-Spiel ohne Bild (schneller Server-/CI-Lauf)

```sh
Outpost.exe -nullrhi -unattended -nopause -PlaytestBot -BotVariant=volltest -BotHitRate=0.45 -BotSeed=20270101 -BotAbortOnStuckSeconds=90 -BotQuitOnFinish -BotReport=Saved/PlaytestReports/volltest_headless.json
```

### Direkt über den Unreal Editor (`-game`)

```sh
UnrealEditor-Cmd.exe game/Outpost.uproject -game -windowed -ResX=1280 -ResY=720 -PlaytestBot -BotVariant=volltest -BotHitRate=0.45 -BotSeed=20270101 -BotAbortOnStuckSeconds=90 -BotQuitOnFinish -BotReport=Saved/PlaytestReports/volltest_editor.json
```

*(Für einen Lauf ohne Bild `-nullrhi -unattended -nopause` statt `-windowed -ResX=1280 -ResY=720` setzen.)*

## 2. Weitere Varianten & wichtige Schalter

| Variante (`-BotVariant=...`) | Wirkung |
| --- | --- |
| `volltest` (Alias: `audit`, `full`) | H1–H9 allein, 45 % Treffsicherheit, 1 Tod & 1 Laden pro Quest, 1 Niederlage gegen jeden Boss |
| `normal` | H1–H9 allein, 45 % Treffsicherheit, ohne erzwungene Test-Tode/Reloads (reine Spielzeitmessung) |
| `schlecht` (Alias: `poor`) | Schwacher Spieler: 24 % Treffsicherheit, langsameres Drehen/Laufen, weniger Ausweichen |
| `speichern` (Alias: `reload`) | Einmal Speichern & Neuladen mitten im Durchlauf (nach 8 Zielen) |
| `zu_zweit` (Alias: `coop75`) | Zweispieler-Lauf mit 75 ms simulierter Netzlatenz (`-BotSlot=0` am Host, `-BotSlot=1` am Client) |

### Wichtige Befehlszeilen-Schalter

- `-BotHitRate=0.45` — Ziel-Treffsicherheit (`0.05` bis `0.95`, Vorgabe `0.45` = 45 %).
- `-BotSeed=20270101` — Fester Zufalls-Startwert zur exakten Wiederholung von Fehlern.
- `-BotDeathPerQuest`, `-BotReloadPerQuest`, `-BotLoseEachBoss` — Einzelschalter für eigene Kombinationen.
- `-BotStuckSeconds=20` — Ab wann eine Stelle ohne Fortschritt als Hänger mit Koordinaten protokolliert wird.
- `-BotAbortOnStuckSeconds=90` — Harte Abbruchgrenze bei Hänger (kein Endlos-Lauf).
- `-BotMaxMinutes=60` — Harte Gesamtlaufzeit-Grenze.
- `-BotReport=<Pfad>.json` — Zielpfad (schreibt automatisch `<Pfad>.json`, `<Pfad>.md` und bei Hänger mit Bild `<Pfad>.png`).
- `-BotQuitOnFinish` — Beendet die Anwendung sauber nach Bericht und ggf. Screenshot-Flush.

## 3. Konsolenbefehle (im laufenden Editor / Development-Build)

- Starten: `outpost.PlaytestBot volltest 20270101 0.45`
- Status abfragen: `outpost.PlaytestBotStatus`
- Stoppen & Bericht sofort schreiben: `outpost.PlaytestBotStop`
- Live-Overrides per CVar: `outpost.Bot.HitRate`, `outpost.Bot.SpeedScale`, `outpost.Bot.TurnSpeed`, `outpost.Bot.StuckSeconds`, `outpost.Bot.LagMs`.

## 4. Bericht lesen & Ziele prüfen

Der Bericht landet unter `game/Saved/PlaytestReports/` (oder dem Pfad aus `-BotReport=...`) als `.json` und `.md`:

- **Ergebnis:** `durchgespielt` oder `hängt bei <Quest> / <Ziel>` (bei Hänger mit Bildpfad `stuckScreenshotPath`).
- **Gesamtzeit (ohne Bot-Pausen):** `netPlaytimeSeconds` zieht Lade-Übergänge, Welt-Wartezeit und erzwungene Test-Tode ehrlich ab. **Jam-Regel (>= 15:00 min):** nur erfüllt, wenn H1–H9 komplett durchgespielt und `netPlaytimeSeconds >= 900`.
- **Bosskämpfe:** getrennte Dauer des Sieglaufs (ohne Test-Niederlage) für **The Porter (Ziel >= 2:00 / 120 s)** und **Die Brutmutter (Ziel >= 3:00 / 180 s)** samt klarem `JA`/`NEIN`.
- **Weitere Abschnitte:** Zeit je Quest, Zeit je Ziel, Munition am Ende jedes Kampfes, Tode mit Ort & Ursache, Hänger (> 20 s) mit Koordinaten & Ziel, sowie alle während des Laufs protokollierten `Error`- und `Warning`-Zeilen.

## 5. Automatisierte Bot-Unit-Tests

```sh
UnrealEditor-Cmd.exe game/Outpost.uproject -ExecCmds="Automation RunTests Outpost.PlaytestBot; Quit" -unattended -nopause -nullrhi
```
