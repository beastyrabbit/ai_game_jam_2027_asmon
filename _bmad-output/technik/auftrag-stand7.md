# Auftrag F2: Funde am sechsten gemeinsamen Stand

Gegenprüfung von GPT Astra am 2. Januar 2027 an `jam/spiel` 95bc667, nur gelesen, nicht gebaut. **Kein sicherer Kompilierfehler mehr, alle Punkte aus F1 sind behoben.** Zeilen gelten für 95bc667.

Regeln für beide Code-Teile:

- Basis ist `origin/jam/spiel`. Jeder Teil hat einen eigenen Thread und fasst nur seine Dateien an. Fertiges geht als kleine Commits nach `jam/spiel`, vorher auf den neuesten Stand aufsetzen. Veröffentlichte Commits nie umschreiben.
- Zu jedem Fund ein Test, der vorher rot wäre. Tests nicht lockern.
- Keine neuen Funktionen. Kleinste vollständige Korrektur.
- Vor dem Push wie ein Compiler prüfen: Namen, Felder, Enums, Parameter, Sichtbarkeit, Klammern, Includes, auch in Tests.

## Teil A: Spielstand, Questende und Brutmutter

Dateien: `OutpostSave.*`, `OutpostSession.*`, `OutpostGameMode.*`, `OutpostMenu.*`, `OutpostQuest.*`, `OutpostBoss.*`, `OutpostEnemy.*`, `OutpostScene.*` und deren Tests.

1. **Kritisch: Beenden im Hauptmenü kann den Spielstand überschreiben** (`OutpostMenu.cpp:4962–4967`, `OutpostSession.cpp:553–558`, `OutpostSave.cpp:687–711`). Beim ersten Start gibt es ein leeres Speicherobjekt, `QuitGame()` schreibt es. Wiederholt man das, ist auch die Sicherung weg. Am Anfang von `SaveActiveProfile()`, vor dem Broadcast: `if (!bHasLoadedAnyProfile) { return false; }`. Ein wirklich neues Spiel muss danach trotzdem speichern.
2. **Zweite Brutmutter während des Sturzes** (`OutpostBoss.cpp:1736–1783`, `OutpostEnemy.cpp:1064–1077`, `OutpostQuest.cpp:5516, 5542, 5578, 6289–6294, 6355–6362, 8110–8115`). Zwischen 0,4 und 1,933 s gilt sie als nicht lebend, die Begegnungsprüfung setzt womöglich eine neue. Bei "ist der Gegner da" und in der Fallschleife `IsStateDead()` verwenden. Die Siegessperre bleibt.
3. **Gespeicherte Position geht beim ersten Start allein verloren** (`OutpostGameMode.cpp:891–899, 1048–1064`, `OutpostSession.cpp:592–612`, `OutpostQuest.cpp:2270, 3408–3421`). Nach der Auswahl für den vorhandenen Spieler einmal `TeleportPlayerToSafeSpawn(PC, 0)`, mit den vorhandenen Prüfungen für Aufzug und Sicherheit.
4. **Bewegte Schalter überleben den Neustart** (`OutpostScene.cpp:4388–4435, 4980–5046, 6002`). Vor dem Wiederherstellen alle Schlüssel aus `MovingSwitchStates` mit `ResetMovingSwitchEffect(Key, false)` zurücksetzen.
5. **Ende ohne bestätigtes H9-14** (`OutpostQuest.cpp:3013–3037, 6709–6718, 6735–6798`). Nur als letzte Rettung erlaubt, damit niemand hängen bleibt: erst nach zwei gescheiterten Wiederaufnahmen des Dialogs, mit Warnung im Protokoll. Ein Test für den normalen Weg, einer für die Rettung.
6. `jam/quests` 68cb4ff übernehmen: strengere Tests mit echtem Tod und Laden.
7. Includes ergänzen: `CollisionShape.h` in `OutpostQuest.cpp` und `Tests/OutpostNavigationTests.cpp`.

## Teil B: Schüsse und Trucks

Dateien: `OutpostCharacter.*`, `OutpostMovement.cpp`, `OutpostRescue.cpp`, `OutpostTraffic.*` und deren Tests.

1. **Waffenwechsel verwirft ehrliche Schüsse und erlaubt Doppelschüsse** (`OutpostCharacter.cpp:174–184, 250–275, 2585, 2980, 3232–3249`). Das Zeitguthaben der alten Waffe gilt für die neue. Pistole zu Gewehr: 170 ms Guthaben, der Server verlangt noch 200 ms, der Schuss geht verloren. Gewehr zu Pistole: 305 ms Guthaben, zwei Schüsse im selben Tick. Beim ersten gültigen Schuss nach einem echten Wechsel genau einen annehmen und Guthaben, Zeitbasis und Folgeintervall gemeinsam auf die neue Waffe setzen. Gepufferte Schüsse der Reihe nach. Beide Rechenbeispiele als Test. **Schießgefühl von Gewehr und Pistole bleibt exakt 7f5a804.**
2. **Trucks versetzen Spieler** (`OutpostTraffic.cpp:448, 1658–1707, 1725–1730, 2204–2215`). Sie dürfen niemanden schieben oder teleportieren, auch niemanden unter der Fahrbahn. Vor Erscheinen und vor jeder Bewegung prüft der Server das ganze überstrichene Volumen mit unterer und oberer Grenze. Ist jemand darin, wartet der Truck. Erscheinen nie mitten auf der Strecke neben Spielern.
3. **Trucks, kleinere Lücken:** seitliche Überlappung beim Anhalten prüfen (`1219–1246, 2038–2193`). `outpost.Traffic.ForceFertig` nur außerhalb von Shipping (`48–51`). Höhe und Neigung kommen aus der Strecke statt aus lokalen Bodentraces, damit alle dasselbe sehen (`1602–1722`). Fehlt Strecke, Fahrzeug oder Modell, gibt es keinen Verkehr, keinen Platzhalter (`662–749, 1418–1437`).
4. Includes ergänzen: `Components/SceneComponent.h` in `OutpostCharacter.h`, `CollisionShape.h` in `OutpostMovement.cpp` und `OutpostRescue.cpp`.

## Teil C: Import, macht Bau und Test auf `jam/bau`

1. **Import bricht womöglich vor der ersten Datei ab** (`game/tools/import.ps1:37–50`): PowerShell macht aus einem einzelnen Pfad einen String. Zeile 48: `$pythonCmd = @(Resolve-PythonCommand)`. Den gefundenen Python-Pfad ausdrücklich an den Importprozess weitergeben, weil `sys.executable` in `import_models.py:3728–3732` auf den Unreal-Editor zeigen kann.
2. **22 Spucker-Pfade mit falschem Objektnamen** (`enemies.json:1170–1184, 2655–2669`): hinter dem Punkt `.AS_Beetle_Spitter_` durch `.AS_Spitter02_` ersetzen. Die Importprüfung vergleicht künftig auch den Objektnamen hinter dem Punkt.

## Freigabe

Ein erster Versuch zum Kompilieren und Linken mit 95bc667 ist freigegeben, sobald der PC frei ist. Importieren, Tests mit Spielständen und Packen erst mit den Korrekturen aus A bis C. Ob sich das Schießen genau wie 7f5a804 anfühlt, klärt der Schießraum.

**Ausnahme nur zum Messen:** Sobald 95bc667 oder ein neuerer Stand in Shipping linkt, einmal mit `build.ps1` ohne importierte Modelle packen. Gesucht ist die Größe von Engine und Programm im ZIP, mit den zwanzig größten Dateien. Dieses Paket wird nicht gespielt und nicht weitergegeben. Nach dem ersten Import dieselben Inhalte zweimal packen: mit den jetzigen Einstellungen und mit der verlustarmen Oodle-Texturkompression (RDO), nach der Dokumentation zu Unreal 5.9. Größen und Nahbilder nebeneinander melden, nichts davon ohne Main übernehmen.

**Ergänzung zur Messung, nach `packen-sparen-ue59.md` auf `jam/bau` 96e1e92:** Shipping packt bisher nur mit Kraken Stufe 4. Beim zweiten Packen deshalb zuerst die verlustfreie Kompression allein ändern (Stufe 7, Blöcke mit 256 KB) und messen, auch die Ladezeit. RDO kommt danach als eigener Lauf, damit klar ist, was wie viel bringt. Die Shader-Formate bleiben vorerst alle drei, weil die Grafikkarten der Jury unbekannt sind.

## Nachtrag nach der Gegenprüfung von 13e6d1b

Grok 4.7 hat 13e6d1b gelesen, Main hat die Funde am Code nachgeprüft. **Kein sicherer Kompilierfehler, 13e6d1b darf kompiliert und gelinkt werden.** Importieren, Testen und Packen erst mit N1 und N2. Beides macht der Thread "Schüsse und Trucks" auf `jam/spiel`.

- **N1, Direktstart ohne Hauptmenü verliert die gespeicherte Position** (`OutpostGameMode.cpp:721–768`). Mit `outpost.StartInMenu 0` oder Autopilot erscheint die Figur, bevor das Profil geladen ist. Sie steht am Standardpunkt, und der nächste Speichervorgang überschreibt den alten Ort. Betrifft Tests und Bots, nicht den normalen Start über das Menü. Wird das Profil in `InitializeStandalonePlayerLoadoutIfReady` gerade erst geladen, danach einmal `TeleportPlayerToSafeSpawn(NewPlayer, 0)`. Ein ausdrücklich gewählter Startpunkt (`Spawn`, Schießraum) geht vor. Mit Test.
- **N2, schneller doppelter Waffenwechsel verliert bei Verzögerung ehrliche Schüsse** (`OutpostCharacter.cpp:186–193, 1388–1391`), Fund von Main. Wechselt jemand bei 150 ms Laufzeit zweimal kurz hintereinander, kommt die Nummer des ersten Wechsels zurück, nachdem der zweite schon gesendet ist. `OnRep_ServerWeaponSwapSeq` setzt die eigene Nummer zurück. Die nächsten Schüsse tragen die alte Nummer und werden abgelehnt, bis die zweite Antwort da ist. Ältere Nummern dürfen die eigene nicht zurücksetzen, auch nicht beim Überlauf von 65535 auf 1. Dabei darf kein Zustand entstehen, in dem Client und Server dauerhaft verschiedene Nummern haben, auch nicht, wenn das Inventar auf dem Server gleichzeitig die Waffe wechselt. Tests: zwei und drei schnelle Wechsel mit verspäteter Antwort, Wechsel gleichzeitig mit dem Inventar, Überlauf.
- **Nicht ändern: Rückdatierung um höchstens 0,15 s beim gepufferten Schuss** (`OutpostCharacter.cpp:2969`). Grok hält zwei Pistolenschüsse nach einem Hänger für einen zu viel. Der erste Schuss war aber schon bei `ServerWeaponSwapReadyTime` fällig, und die Rückdatierung geht nie davor zurück. Der zweite kommt höchstens 50 ms früher als sein Abstand, das ist dieselbe Toleranz wie ohne Wechsel. Mit der Zeit des Hängers zu rechnen, würde ehrliche Schüsse wieder verwerfen. Dafür einen Test ergänzen: über eine längere Folge mit Hängern nie mehr Schüsse als Zeit seit Bereitschaft geteilt durch das Intervall, plus eins, mit 50 ms Toleranz.
