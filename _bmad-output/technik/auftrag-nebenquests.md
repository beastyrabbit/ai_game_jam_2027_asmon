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
