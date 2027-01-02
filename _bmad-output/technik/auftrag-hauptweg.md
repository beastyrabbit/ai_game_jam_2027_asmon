# Auftrag HW1: Der Hauptweg von Anfang bis Ende

Prüfung des ganzen Hauptwegs durch Gemini Neon am 2. Januar 2027 an 0b494ba, die schwersten Funde von Main am Code nachgeprüft. **Allein kommt man durch, aber ein großer Teil von H2 wird übersprungen.** Zeilen gelten für 0b494ba.

Branch `jam/fix-hauptweg`, Basis `origin/jam/spiel`. Der Ablauf im Koop und das Ende H9 gehören zu [auftrag-koop.md](auftrag-koop.md).

1. **H2 endet schon in Raum 2** (`quests.json:937–1135`). `h2_clear_rooms` verlangt 12 Gegner, 13 stehen schon bis zum zweiten Raum bereit. Danach fehlen H2-03 und H2-04, die Wanddurchbrüche und der ganze Kampf im Innenhof. Das Ziel ist erst geschafft, wenn der Weg bis zum Durchgang zu The Porter gegangen und der Innenhof freigekämpft ist. Porter-Dialog und Porter erst dort. Auslöser so setzen, dass sie nicht durch eine Wand oder vom Nachbarraum aus losgehen. Wer vorausrennt, bekommt die Kämpfe trotzdem.
2. **Offener Schacht nach der Brutmutter** (`quests.json`, Abschluss von `h8_down_into_nest`). `set_gate` öffnet `porter_sperre`, obwohl oben keine Kabine steht. Die vier Türen am Aufzug steuert nur noch der Aufzug.
3. **The Porter:** zwölf Helfer statt sechs, weil `quests.json` und `bosses.json` beide welche schicken. Nur noch `bosses.json`.
4. **Neustart nach einem verlorenen Bosskampf** (`OutpostRescue.cpp:1081–1140`, `OutpostQuest.cpp:6501–6595`). Die Spieler stehen wieder auf, bevor die Quest es merkt. Helfer, Eier und ausgelöste Ereignisse bleiben dann stehen. Erst die Quest für diese Arena zurücksetzen, dann aufstehen lassen.
5. **Hauptmenü ohne "Neues Spiel"** (`OutpostMenu.cpp:1886–1892`). Gibt es einen Spielstand, heißt der erste Eintrag "Fortsetzen", darunter "Neues Spiel" mit Rückfrage. Der alte Spielstand bleibt als Sicherung liegen und wird nicht sofort gelöscht. Nach dem Ende führt "Neues Spiel" wieder an den Anfang. Wortlaut kurz, Aussehen wie die vorhandenen Einträge.
6. **Hinweis an Nachschubkisten verkehrt herum** (`OutpostHud.cpp:995`). Geschlossen: "öffnen". Offen und noch nicht genommen: "nehmen". Danach kein Hinweis mehr.
7. **H1, Anfang** (`quests.json:310–490`). Die drei Sätze zu den Waffen kommen alle im ersten Bild. Sie sollen einzeln kommen, wenn man vor der jeweiligen Waffe steht. Eine echte Auswahl aus drei Waffen gibt es vorerst nicht. H1-09 bis H1-14 laufen nicht in den ersten Kampf hinein. Garrity steht erst am Nordtor, wenn die Story ihn dort braucht. Der Weg zur unteren Ebene bleibt bis H2 zu.
8. **H7, Reihenfolge** (`quests.json:1975`, `dialog.json:1405–1600`). Calders Tod H7-10 bis H7-13 kommt erst nach der ersten Salve mit Patience und H7-09. H7-15 bis H7-27 laufen im ruhigen Gesprächsmodus am Ort aus der Vorlage.
9. **H8:** Beim ersten Schrei der Brutmutter den Warnruf H8-12 auslösen. Ihre Phasen 2 und 3 bleiben aus, das ist so entschieden (`game-design.md`).
10. **Rufe** R-01, R-02, R-04 und R-05 aus `hauptquests.md` anschließen, mit Abstand, damit sie nicht nerven.
11. **Leistung:** `OutpostAmbientDrones` und `OutpostTraffic` suchen in jedem Bild in allen Objekten der Welt nach Bossen. Stattdessen eine kleine Liste der aktiven Bosse führen. Suchen von Patrouillen, Tor-Kampf und Boss-Neustart auf höchstens viermal pro Sekunde. Im HUD die zwei Durchläufe über alle Gegner zusammenlegen.

Texte und Abläufe kommen aus `story/hauptquests.md`, nichts dazuerfinden. Zu jedem Punkt ein Test, der vorher rot wäre. Das Schießgefühl 7f5a804 bleibt unberührt.
