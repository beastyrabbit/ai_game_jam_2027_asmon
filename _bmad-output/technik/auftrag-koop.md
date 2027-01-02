# Auftrag KO1: Zusammen spielen auf dem Server

Aus derselben Prüfung wie [auftrag-hauptweg.md](auftrag-hauptweg.md). **Zu zweit lässt sich das Spiel heute nicht sauber durchspielen.** Zeilen gelten für 0b494ba. Branch `jam/fix-koop`, Basis `origin/jam/spiel`.

1. **Es gibt keine Gruppen** (`OutpostQuest.cpp:2221–2310`). `SetPlayerParty` rufen nur der Konsolenbefehl und der Testbot auf, jeder spielt für sich. Einfache Gruppe für zwei bis fünf Spieler: einen Mitspieler in der Nähe ansehen und einladen, annehmen oder ablehnen, in der Gruppe die Namen und das Leben der anderen sehen, im Escape-Menü verlassen. Der Einladende führt die Gruppe. Questfortschritt und Gegner zählen für alle in der Nähe. Nach einem Verbindungsabbruch ist man wieder drin. **Niemand wird von selbst in eine Gruppe gesteckt**, denn auf dem Server spielen viele gleichzeitig, "zusammen und doch allein". [Main, aus den Vorgaben des Users]
2. **Der Server speichert keinen Questfortschritt** (`OutpostQuest.cpp:2025, 2604`, `OutpostSave.cpp:1053–1180`). Nach einem Neustart steht man im Nest hinter verschlossenen Türen und hat wieder H1. Questfortschritt je Spieler wie das Inventar speichern und laden, mit derselben Sicherheit gegen kaputte Dateien. Passt ein gespeicherter Ort nicht zum Fortschritt, geht es am letzten sicheren Punkt weiter.
3. **Verbindungsabbruch im Aufzug** (`OutpostGameMode.cpp:706–720, 812–820`). Man fällt danach in den leeren Schacht. Dieselbe Prüfung wie beim Spielen allein benutzen.
4. **Gespräche und Ende laufen bei Mitspielern auseinander** (`OutpostConversationUi.cpp:1150–1365`, `OutpostDialog.cpp:1388–1407`, `OutpostEndingUi.cpp:1665–1710`, `dialog.json:2060`).
   - Der Server gibt den Takt für Gesprächspausen und die Lichter am Horizont vor, allein und im Koop gleich. Die Pause nach H9-11 gibt es nur einmal, heute kommt sie allein zweimal.
   - Mitspieler sehen H9-12 bis H9-14 vollständig, bevor der Titel kommt.
   - Eine Auswahl wie bei H2-14 erscheint auch, wenn gerade gekämpft wird.
   - Überspringen trifft nie die nächste Zeile.
5. **Ende H9:** Spricht einer auf dem Dach mit Garrity, reißt es die anderen nicht von unten mit. Es beginnt für alle in der Gruppe, die auf dem Dach sind, die übrigen bekommen einen Hinweis und können nachkommen.
6. **Hinweise "E" bei Mitspielern:** Eingesammelte H2b-Teile zeigen keinen Hinweis mehr, offene Nebenziele schon.
7. **Patience:** `bPatienceUnlocked` braucht ein `OnRep`, damit Magazin und Platz sofort stimmen. Sonst nichts an den Waffen ändern.
8. **Gastgeber im eigenen Spiel** (`OutpostSession.cpp:42–56`) erscheint nie. Wir bieten das im Menü nicht an. Nur den kleinen Fehler beheben, keine Funktion daraus machen.

Server-Adresse und Schlüssel der Spieler kommen nie in Logs, Oberfläche oder Repo. Tests mit Server und zwei Clients, wo es der Testaufbau hergibt: gemeinsam, getrennt, einer stirbt, geht, kommt wieder, Neustart des Servers an jeder Hauptquest.
