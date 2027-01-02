# Auftrag NQ1: Die ersten fünf Nebenquests

Vorlage: [nebenquests.md](../story/nebenquests.md), freigegeben vom User. N8, N12 und N15 stecken schon in H2b. Jetzt folgen die fünf, die dort als Nächstes genannt sind und nur Ruine, Outpost und die ersten Gegner brauchen: **N2 One Short, N4 Tags, N16 Hold That Pose, N17 Top of the Board, N39 Known Offenders.**

Branch `jam/nebenquests`, Basis `origin/jam/spiel`. Er kommt erst nach dem ersten erfolgreichen Bau des Kerns in `jam/spiel`.

- Das vorhandene Questsystem benutzen: `quests.json`, `dialog.json`, `OutpostQuest.*`. Neue Zieltypen nur, wenn kein vorhandener passt, und dann so, dass die übrigen Nebenquests sie mitbenutzen können.
- Texte, Figuren, Orte und Belohnungen genau aus der Vorlage. Nichts dazuerfinden. Fehlt ein Wert oder ein Ort, einen Vorschlag in der Übergabe nennen und mit einem klaren Platzhalter weiterarbeiten.
- N2 lässt die Wahl durch Handeln, das Spiel wertet nicht. Dass ein Spieler gerade keine Entscheidung trifft, darf ihn nie festhalten.
- N17 und N39 lassen sich immer wieder spielen. Belohnungen dürfen sich dabei nicht ausnutzen lassen.
- Nebenquests halten die Hauptquests nie auf: nicht während der großen Welle, nicht im Nest, nicht im Bosskampf. Sie funktionieren allein und zusammen, mit späterem Beitritt, Tod, Speichern und Laden.
- Das Questbuch zeigt sie getrennt von den Hauptquests.
- Je Quest ein Durchlauftest mit Tod und Neuladen an jeder Stufe, dazu Tests für Wiederholung und für beide Ausgänge von N2. Der Spiel-Bot bekommt sie als abschaltbaren Zusatz, seine Messung der Hauptquests bleibt vergleichbar.

## Nachbesserung nach der Gegenprüfung von 451d20f

Gegenprüfung durch einen zweiten Neon-Thread, Vorrang, Sperre und Dauersuche hat Main am Code bestätigt. **Der Zweig darf noch nicht in `jam/spiel`.** Zeilen gelten für 451d20f. Der Hauptweg geht immer vor.

1. **Vorrang der Hauptquests** (`OutpostQuest.cpp:5519–5640, 6867–6935`). Bei E zuerst alle Hauptquests prüfen, nur ohne Treffer die Nebenquests, und nach dem ersten Treffer aufhören. Während Welle, Nest und Bosskampf ruhen auch schon laufende Nebenquests. N2 entscheidet sich in dieser Zeit nie von selbst. Abgabe und Angebot von N4 deutlich neben den Schrein legen, damit Patience (H7) und die Lautsprecher (H2b) frei bleiben.
2. **Dauersuche** (`9442–9549`). Höchstens zweimal pro Sekunde, vorhandene Modelle einmal merken, die Liste der Questgegner statt aller Gegner benutzen.
3. **Hinweise "E"** für Angebote, den Feldfunk in N2 und den Schießstand. Nur der kleinste Anschluss in `OutpostHud.cpp`, dort arbeitet auch `jam/fix-hauptweg`.
4. **N17:** Die drei Schwierigkeiten sind bei Dunmore frei wählbar, auch nach dem ersten Sieg. Bei Verbindungsabbruch endet der Lauf ohne Wertung. Ausstehende Belohnungen überleben das Neuladen. Zielscheiben laden ihr echtes Modell und zählen nicht als Abschüsse.
5. **N39:** Nach dem ersten Abschluss beginnt die Jagd nur noch am Aushang, nicht von selbst.
6. **N16:** Nachkommende Gegner geben keine Seelenkraft und keine Beute.
7. **The Choirboy:** Der hohe Ton ist bei allen Spielern zu hören. Die Eigenschaften der vier besonderen Gegner werden übertragen, damit Treffer richtig angezeigt werden.
8. **Nine Lives** flieht auf dem Laufnetz zu einem erreichbaren Ort, dreht sich nicht auf der Stelle und wird gerettet, wenn er hängen bleibt.
9. **Zählung:** Der Abspann zählt nur Hauptquests. Nebenquests stehen getrennt und nur, wenn sie im fertigen Spiel vorhanden sind.
10. Nach einer Entscheidung auch die äußere Schleife verlassen (`5591–5606, 6914–6929`). Beim Laden gesperrte Quests überspringen (`2686–2710`).
11. **Tests mit echtem Spielverhalten:** Schuss auf die Zielscheibe, Hinweis im HUD, Angriff von The Choirboy, Wiederbelebung durch Mother's Help, N4 und Patience gleichzeitig am Schrein.
