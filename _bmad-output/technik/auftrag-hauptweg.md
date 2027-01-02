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

## Nachtrag nach der Gegenprüfung von 23ac338

Gemini Neon hat 23ac338 gelesen, nicht gebaut. **Kein Kompilierfehler gefunden, aber noch nicht reif für `jam/spiel`.** Main hat 1 bis 4, 6 und 7 am Code nachgesehen, sie stimmen. Die übrigen Punkte vor dem Ändern selbst am Code prüfen. Zeilen gelten für 23ac338. Jeder Punkt bekommt einen Test, der den echten Spielweg geht, ohne Abkürzung an der Lücke vorbei.

1. **Kritisch: Nach "Neues Spiel" wird das Inventar nie mehr gespeichert** (`OutpostMenu.cpp:4909`, `OutpostInventory.cpp:2040`). `InitializeLoadout(..., false)` schaltet das Speichern ab, und niemand schaltet es wieder ein. Bevorzugt: nach dem Sichern des alten Stands die Karte frisch laden (`RequestLocalWorldReload`), dann sind auch Position, Tore, Gegner und Kisten sicher am Anfang. Beim Entladen darf der alte Fortschritt nicht in das neue Profil geschrieben werden. Geht das nicht sauber, zuerst das leere Profil aktivieren und dann mit `true` initialisieren. Dann auch belegen, dass die Figur am Anfang steht, wenn man aus einem laufenden Spiel ins Hauptmenü gegangen ist. Test: neues Spiel, Waffe nehmen, speichern, laden, Waffe ist da.
2. **Kritisch: Innenhof in H2 kann hängen bleiben** (`quests.json:1072–1146`, `OutpostQuest.cpp:4380, 6608`). Die Galerie ist nur ein Ring (Radius 1700 bis 2200, Höhe 600). Alle vier Läufer und ein Schütze erscheinen daneben in der Luft. Punkte auf den Ring legen, kleine Streuung. Der Auslöser muss auch den Weg außen herum erfassen, ohne durch die Wand von Raum 3 zu reichen. Gegner, die zu tief gefallen sind oder dreimal feststecken, immer an einen erreichbaren Platz im Innenhof setzen. Das HUD zeigt die Gegner, die wirklich noch fehlen. Keine Toleranz nach dem Motto "einer darf übrig bleiben".
3. **Kritisch: Ein besiegter Boss steht wieder auf** (`OutpostRescue.cpp:1100–1119`, `OutpostBoss.cpp:3166`). Stirbt der letzte Spieler im selben Moment wie der Boss, setzt der Ersatzweg ihn ungeprüft zurück. Ist der Boss tot, im Todessturz oder der Sieg gesperrt, wird weder er noch die Quest zurückgesetzt. Die Spieler stehen trotzdem auf.
4. **Hoch: H1 hängt im Koop** (`OutpostQuest.cpp:3673, 4596, 4708`). Überspringt einer den Dialog und tötet das erste Monster, zählt es für den anderen nie. Vorgemerkte Abschüsse auch am Ende der Verzögerung anrechnen.
5. **Hoch: Calders Tod kann ausfallen** (`quests.json:1921`, `OutpostQuest.cpp:4609`). Laut Vorlage kommt H7-09 bei der **ersten Salve** mit Patience, nicht beim ersten Abschuss. Auslösen, sobald ein Mitglied der Gruppe im letzten Ansturm mit Patience schießt, für alle Teilnehmer der Welle. Schießt niemand damit, kommen H7-10 bis H7-13 spätestens vor H7-14, dann ohne H7-09.
6. **Hoch: Hinweis an Kisten bleibt bei Mitspielern stehen** (`OutpostHud.cpp:5526, 5645`). Auf dem Client die übertragenen Daten nehmen, nicht das leere Questsystem.
7. **Hoch: R-02 kommt im Spiel nie** (`npcs.json:214`). Dunmore nimmt nie Schaden. Kleinste Lösung ohne neues Kampfsystem: In der großen Welle H7 geht er einmal zu Boden, wenn ein Gegner nah an ihn herankommt, sagt R-02 und steht nach wenigen Sekunden wieder auf. Er stirbt nie.
8. **Mittel: Hauptmenü liest den Spielstand in jedem Bild von der Platte** (`OutpostMenu.cpp:1917, 3158`). Ergebnis merken, neu prüfen beim Öffnen, nach dem Speichern und nach "Neues Spiel".
9. **Mittel: Tote Bosse bleiben in der Liste** (`OutpostBoss.cpp:1610, 3139, 3759`). Beim Tod austragen und danach nicht wieder eintragen. Ein Neustart trägt ihn wieder ein.
10. **Mittel: Ruhige Szene nach H7 bricht ab** (`dialog.json:1630`, `npcs.json:88`). Ovid und Garrity bleiben bis H7-27 an der Südmauer. H7-27 läuft im selben Gespräch, Tully steht dabei, das Rauschen kommt als Ton.
11. **Mittel: Wer in H1 vorausläuft, findet das erste Monster nicht** (`quests.json:472`). Ist der Spieler nach H1-14 weit weg vom Deck, erscheint es auf seinem Weg, mit sichtbarem Ziel.
12. **Alte Spielstände:** Wer hinter der geschlossenen Sperre zur unteren Ebene geladen wird, steht danach davor am Nordtor.
13. **Sicherung beim neuen Spiel** (`OutpostSave.cpp:821`): nie eine ältere Sicherung überschreiben, Sperrdatei immer aufräumen, bei einem Fehler eine kurze Meldung im Menü.

Danach kommt der Zweig zusammen mit dem Koop in den nächsten gemeinsamen Stand.
