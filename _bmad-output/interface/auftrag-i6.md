# Auftrag I6: Gespräch, Tod mit Rettungsdrohne, Ende

Vom User am 2027-01-01 freigegeben. Maßgeblich sind die Entwürfe [Gespräch und Tod](gespraech-drohne/vorschau.html) und [Ende](abspann/vorschau.html), die Einzelheiten stehen in [entscheidungen.md](entscheidungen.md) unter "Gespräch und Tod, zweite Fassung" und "Ende mit Abspann, zweite Fassung". `szenen-ende/` ist überholt.

## Aufteilung

| Teil | Wer | Inhalt |
| --- | --- | --- |
| I6a Gespräch | Menüs, Ablauf der Zeilen mit Quests | Anzeige, Auto, Skip, Log, Antworten, Kamera zum Sprecher |
| I6b Tod | Programmierung | liegender Körper, Drohne, Serum, Aufhelfen, sichere Punkte, Boss |
| I6b Anzeigen | Menüs | Todesbild, Flughilfe, Entfernung, Serum |
| I6c Ende | Menüs, Auslöser bei Quests | Dachszene live, Titel, Abspann, letzter Bildschirm |
| Modell der Drohne | 3D-Modelle | fertig, `jam/modelle` 6c50385, `art-source/export/drone/` |
| Fernziele und Nachthimmel | 3D-Welt | Stadt mit einem Licht, Mine, drei Anflugringe |
| Köpfe für Nahaufnahmen | U4 | bis dahin zeigt die Kamera den Oberkörper |
| Bilder für den Abspann | Bau und Test | sechs Aufnahmen aus dem fertigen Spiel |

Reihenfolge: zuerst I6b, weil der Tod jeden Spieler trifft. Dann I6a, dann I6c. Alles erst nach den roten Tests aus 74fdce4.

## I6a Gespräch

- Die Regel "Dialoge halten niemanden fest" gilt für Hauptszenen an sicheren Orten nicht mehr. Dort wechselt die Kamera zum Sprecher. Wer im Gespräch ist, kann nicht getroffen werden. Die Welt läuft weiter, in der Gruppe sieht jeder die Szene für sich.
- Rufe im Kampf, Funk und alle Zeilen im Nest bleiben Untertitel ohne Kamerafahrt.
- Auto wartet auf das Ende der Stimme und danach 0,5 Sekunden. Solange es keine Stimmen gibt, zählt die vorgesehene Dauer der Zeile. Bei Antworten hält Auto an.
- Skip springt bis zur nächsten Antwort oder ans Ende. Folgen für die Quest laufen dabei genauso ab wie beim Zuhören.
- Spare spricht nie. Die Gesten "Nod" und "Shake your head" bei H2-14 ändern den Verlauf nicht.
- Kein Gespräch darf hängen bleiben: Trennung, Tod des Sprechers, Weggehen und Neuladen beenden es sauber.

## I6b Tod

- Ersetzt das Zurücksetzen nach 2,5 Sekunden (`RespawnSeconds` in `OutpostCharacter.cpp:49` auf `jam/spiel`).
- Der Server entscheidet über Tod, Serum und Aufhelfen. Die Drohne gehört genau einem Spieler, Gegner beachten sie nicht, sie kann nichts auslösen und nichts aufheben.
- Modell der Drohne: `SK_Rescue` mit zwei weiteren Detailstufen und den Bewegungen `Hover`, `Bank`, `Land` und `Serum`, Maße in `Rescue.json`. Im Clip `Serum` ist die Übergabe bei 1,5 Sekunden, 25,5 cm hinter der Drohne.
- Der letzte sichere Punkt ist je Gebiet festgelegt. Im Nest ist es die Schleuse.
- Serum: E halten, Aufstehen am Körper mit halbem Leben und 3 Sekunden Schutz. Man verliert nichts.
- Ist der Körper nicht erreichbar, darf die Drohne bis zu 10 m daneben landen. Der Ort zum Aufstehen muss begehbar sein.
- Gruppe: Begleiter und Mitspieler helfen auf, ohne Serum.
- Boss: Die Drohne wartet am Eingang. Liegen alle oder ist man allein, beginnt der Boss neu, ohne dass Questfortschritt verloren geht.
- Gespeicherter Stand: Wer liegend das Spiel verlässt, steht beim Laden am letzten sicheren Punkt.
- Das Todesbild nennt Gegner, Angriff und einen Satz, was dagegen hilft, dazu die zwei Treffer davor. Kein Blut. Flüssigkeiten sind nie rot, das Serum ist bernsteinfarben.

## I6c Ende

- Die Dachszene läuft live mit der eigenen Figur, Rüstung und Waffe. Nach "Four hundred and eleven" gehen die drei Fernziele nacheinander an.
- Daten dafür liefert 3D-Welt in `art-source/export/world/horizon/ende.json` auf `jam/welt`, Commit 28cf390, Anleitung `_bmad-output/welt-modelle/dach.md`. Auslösen nach H9-11 und vor H9-12. Schalter in dieser Reihenfolge: `h9_forbearance`, `h9_deep_kindness`, `h9_safe_arrival`. Alle beginnen mit `hidden: true`, eigene Fernmodelle ohne Kollision. Der letzte Schalter startet drei Ringe über die Materialplätze `M_H9_Ring1` bis `M_H9_Ring3` und die Lichter `Anflugring1` bis `Anflugring3`, versetzt um 0, 0,38 und 0,76 Sekunden. Standplätze der Figuren stehen unter `cast`, die Kamerafahrt unter `camera`. Der Nachthimmel kommt als `Night_C.png` mit Anleitung.
- Titel, "Posts gone quiet" von 412 auf 411, "End of chapter one", Abspann, "Thank you for playing.", dann Keep playing, Credits, Main menu.
- **Das Wort "Demo" steht nirgends im Spiel.**
- Der Abspann liest `credits.txt`. Vor der Abgabe gleicht Main die Liste mit `ki-und-assets-protokoll.md` ab. Der Name unter "Created by" fehlt noch, er kommt vom User.
- Das Ende erscheint auch, wenn eine Zeile hängt. Dafür gilt das Sicherheitsnetz von 90 Sekunden bei den Quests.

## Controller

Gespräch: A weiter und bestätigen, Y Auto, X Skip, View Log, B beenden. Drohne: RT fliegen, linker Stick lenken, Y Autopilot, A halten für das Serum. Rennen L3, Hocken R3, Fähigkeit 9 auf LB und R3.

## Abnahme

- Automatische Tests: allein sterben und zurückfliegen, Autopilot bis zum Körper, unerreichbarer Körper, Aufhelfen durch Begleiter und Mitspieler, alle liegen beim Boss, Verlassen im Liegen, Skip mit Questfolgen, Ende mit und ohne Überspringen.
- Der Spiel-Bot stirbt mindestens einmal und kommt von selbst zurück ins Spiel.
- Bilder von jedem Bildschirm bei 1920 × 1080 und 1280 × 720.
