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

## Nachbesserung nach der Gegenprüfung von df6db3c

Gegenprüfung durch einen zweiten Neon-Thread. Die Punkte 1 bis 4, 6 und 8 hat Main am Code bestätigt. **Der Zweig darf noch nicht in `jam/spiel`.** Aufzug, Hinweise "E", Patience und Gastgeber sind in Ordnung. Zeilen gelten für df6db3c.

1. **Gesprächsprotokoll schließt nicht mehr** (`OutpostConversationUi.cpp:1842–1850`), auch beim Spielen allein. Escape und B am Controller müssen es auf dem Server genauso schließen wie H.
2. **Spielstände vergiften die Welt** (`OutpostQuest.cpp:3137, 3186–3204, 3428–3490, 3813–3823`). Die Datei eines Spielers auf dem Server enthält nur seinen eigenen Fortschritt. Hof, Tore, Ereignisse und Weltmarken leitet der Server beim Laden aus diesem Fortschritt ab.
3. **Ende H9 für Nachzügler** (`OutpostEndingUi.cpp:1748–1759`, `OutpostQuest.cpp:5703–5749`). Die Lichter am Horizont gelten je Spieler und erst nach dessen eigenem H9-11.
4. **Einladungen** (`OutpostQuest.cpp:2498–2609`): Eine offene Einladung wird nie von einer anderen ersetzt, die Antwort nennt die Einladung, auf die sie sich bezieht. Nach Ablehnen 60 Sekunden Pause für denselben Absender. Beide müssen leben, eine Figur haben, nah sein und sich sehen. Im Menü lässt sich "Einladungen ablehnen" einschalten.
5. **Bedienung:** Eingeladen wird **nicht mehr mit E**. Dafür eine eigene Aktion, die es auch am Controller gibt, mit Hinweis nur, wenn man jemanden länger als eine halbe Sekunde ansieht. Annehmen und Ablehnen ebenfalls am Controller. Keine dieser Tasten wirkt, solange ein Fenster oder Gespräch offen ist. Tasten über `OutpostInputRouter`, umbelegbar, keine doppelte Belegung.
6. **Große Welle** (`6513–6604`): Fortschritt bekommt nur, wer verbunden, in der Nähe und mit aktivem Wellenziel dabei ist. Unbeteiligte zählen nicht als Teilnehmer.
7. **Später dazukommen** (`3336–3355`): Der Hofzustand steht in `E.Target`, nicht in `StringValue`. Ein neuer Spieler darf die laufende Nacht nie auf Tag stellen.
8. **Netzlast** (`7590–7598, 8103–8264`): Nur bei echten Änderungen übertragen. Eigene Ziele, Gruppe und Einladungen gehen nur an den Spieler selbst und seine Gruppe, nicht an alle.
9. **Kennungen:** `PlayerKey` geht nicht an andere Clients und steht nicht in Logs. Namen im HUD laufen immer durch den vorhandenen Filter.
10. Kaputte Sicherungsdatei mit in Quarantäne. Auf dem Server den Ort zusammen mit dem Questfortschritt sichern.
11. Untertitel H9-12 bis H9-14 bleiben stehen, bis weitergeschaltet wird.
12. **Tests mit echtem Server und zwei Clients**, soweit Unreal das ohne Fenster erlaubt. Geht es nicht, sagen warum, und einen festen Ablauf für einen Test von Hand mit zwei gestarteten Spielen schreiben.

**Nur untersuchen, nicht bauen:** Was geschieht, wenn auf einem Server ein neuer Spieler in H1 und ein fertiger in H9 zusammen sind? Liste je Ort und Quest, was für den Neuen kaputt oder verwirrend ist: Tore, Hof, Nacht, Bosse, Figuren. Geplant sind dafür getrennte Phasen (`game-design.md`). Dazu zwei Vorschläge mit Aufwand, als `technik/phasen-analyse.md`. Entschieden wird danach.

## Zweite Nachbesserung nach der Gegenprüfung von fa7afde

Gemini Neon hat fa7afde gelesen, nicht gebaut. Spielen allein wird nicht schlechter, das Schießgefühl ist unberührt, Spielstände und Sicherheit sind bis auf Punkt 5 in Ordnung. **Noch nicht reif für `jam/spiel`.** Main hat 1 bis 6 am Code bestätigt. Zeilen gelten für fa7afde.

1. **Kompilierfehler** (`Tests/OutpostCoopTests.cpp:1026, 1087`): `UOutpostSaveSubsystem::Get` gibt es nicht, es heißt `Find`.
2. **Kritisch: Nach dem Anmelden fehlen Quest und Gruppe** (`OutpostGameMode.cpp:640–661`, `OutpostQuest.cpp:2321`). Der Abgleich läuft, bevor das Inventar die Kennung des Spielers kennt. `ResolvePlayerKey` fragt deshalb zuerst die Anmeldung im GameMode, und nach dem Anmelden wird der Stand einmal ausdrücklich übertragen. Die Reihenfolge "Questfortschritt vor Inventar" bleibt, sie ist Absicht.
3. **Hoch: "Einladungen ablehnen" wirkt nach dem Beitritt nicht** (`OutpostQuestController.cpp:125, 583`). Die Einstellung kommt an, bevor der Spieler angemeldet ist, und wird verworfen. Nach dem ersten Empfang des eigenen Stands noch einmal senden, auch nach einem Wiederverbinden.
4. **Hoch: Nach H7 bleibt es für immer Nacht** (`OutpostQuest.cpp:5101–5111`). Während der Welle bleibt Nacht. Danach wird ein Lichtwechsel nur verworfen, wenn er aus einer früheren Quest kommt als das aktuelle Licht. H8 und H9 schalten normal um.
5. **Spielerkennung im Log** (`OutpostQuest.cpp:3912`): `RedactPlayerKeyForLog` verwenden.
6. **Mittel: Ein Neuer in H1 schaltet Dinge in der Welt aus** (`OutpostQuest.cpp:5043`): `bruch`, `luke`, `zeichen` und `bolzen`. Sind auf dem Server schon andere weiter, darf H1 diese Schalter nicht zurücksetzen.
7. **Dialoge der großen Welle hört nur der erste Spieler** (`OutpostQuest.cpp:7127, 7244, 7262`, nur gemeldet, zuerst prüfen). Alle Teilnehmer der Welle hören sie. H7-09 bis H7-13 gehören dem Hauptweg, dort nichts ändern.
8. **Tests über den echten Weg:** Anmelden über `RegisterAuthenticatedPlayer` mit anschließender Prüfung von Quest und Gruppe, Ablehnen über die Einstellung, Licht von H7 über H8 nach H9, Patience auf dem Client ohne vorheriges `SetPatienceUnlocked`, Einladung ohne Sichtkontakt.

Danach baut der Mac den Zweig, vor dem Zusammenführen mit dem Hauptweg.
