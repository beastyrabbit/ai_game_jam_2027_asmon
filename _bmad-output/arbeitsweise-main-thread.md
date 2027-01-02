# Arbeitsweise: Main-Thread und Fachthreads

Stand 2027-01-01, 16:50 Uhr. Interne Kennungen und Maschinendaten stehen nur lokal.

## Rollen

- **Main** bleibt bis zum Ende des Jams offen. Main startet Threads, sammelt Ergebnisse, löst Widersprüche und hält den Stand in `main-status.md` fest.
- **Fachthreads mit dem User** klären je ein Thema. Der User diskutiert dort direkt und entscheidet, wann es fertig ist.
- **Arbeitsthreads ohne User** (vor allem Implementierung) steuert und schließt Main selbst.
- **Main und die Bereichsleitungen starten Threads.** Seit dem 2. Januar steuert **3D-Leitung** alle 3D-Threads. Fachthreads starten weiter keine. [User, 2027-01-02]
- **Früher: Nur Main startet Threads.** Braucht ein Thema einen eigenen Thread, schickt der Fachthread Main einen fertigen Auftrag. Main startet ihn und legt ihn in die Projektgruppe, damit der User ihn in seiner Liste sieht. Das gilt auch, wenn der User im Fachthread nach einem eigenen Thread fragt. [Vorgabe des Users, 2027-01-01]
- **Entwurf und Umsetzung macht der Fachthread selbst**, nicht über Helfer, die als eigene Threads erscheinen.
- **Kurze Zuarbeit** bleibt erlaubt: unabhängige Vorschläge, Gegenprüfung, Council oder Recherche durch andere Modelle. Das Ergebnis steht immer im Fachthread, der User muss dafür nie woanders hinschauen.

## Lieber ein neuer Thread als ein ewiger

Vorgabe des Users vom 2. Januar 2027: eher spezialisierte Threads öffnen, als einen ewig wiederzuverwenden. Beim Zusammenfassen langer Threads gehen Informationen verloren.

- **Ein Thread, ein abgeschlossenes Thema**, zum Beispiel "Läufer" oder "Sturmgewehr", nicht "alle Gegner". Ist das Thema fertig, schreibt der Thread seine Übergabe und wird abgelegt. Das nächste Thema bekommt einen neuen Thread.
- **Neuer Thread statt Folgeauftrag**, wenn das Thema wechselt, der Thread schon einmal zusammengefasst wurde oder über rund 1.500 Einträge hat. Nie mitten in einer Arbeit wechseln, sondern am nächsten fertigen Stand.
- **Der neue Thread muss ohne den alten auskommen.** Alles Nötige steht in Dateien: Ziel, Urteile des Users im Wortlaut, was versucht wurde und warum es verworfen wurde, Pfade, Skripte, Maße, offene Mängel, nächster Schritt. Dazu der Link zum alten Thread zum Nachlesen.
- **Übergabe laufend pflegen**, nicht erst am Ende: je Thema eine Datei `uebergabe.md` im eigenen Ordner, nach jedem wichtigen Urteil und jedem Commit ergänzt.
- Spricht der User gerade in einem Thread, bleibt dieser offen, bis das Gespräch zu Ende ist.
- Alte Threads werden abgelegt, nie gelöscht.

## Übergabe

1. Main startet den Thread mit Ziel, Grenzen und nötigen Dateien.
2. Der Thread zeigt dem User erste Entwürfe oder stellt seine erste Frage.
3. Der User sagt im Thread sinngemäß: "Gib die Infos an Main."
4. Der Thread schickt Main eine Übergabe: Entscheidungen, Dateipfade, offene Punkte, benutzte KI-Werkzeuge, fremde Assets mit Lizenz.
5. Main prüft die Dateien, trägt den Stand ein, committet und settelt den Thread.

Ohne Freigabe des Users gilt ein Fachthread nicht als fertig.

## Keine Zeit verlieren

Vorgabe des Users vom 2027-01-01: Ist etwas fertig, beginnt der nächste Schritt sofort.

- **Main startet Folgearbeit selbst**, sobald ihre Voraussetzungen erfüllt sind, und fragt dafür nicht nach. Gefragt wird nur bei Kosten, neuen Konten, Veröffentlichungen und echten Richtungsentscheidungen.
- **Einzelne fertige Teile reichen.** Die Umsetzung wartet nicht auf das ganze Thema. Ein bestätigter Gegner geht sofort an die 3D-Modelle, auch wenn andere noch offen sind.
- **Offene Fragen halten nur das auf, was von ihnen abhängt.** Alles andere läuft mit einer notierten Annahme weiter.
- Nach jeder Übergabe und bei jeder Kontrolle geht Main die Tabelle "Nächste Schritte" in `main-status.md` durch, startet alles Freie und trägt den Grund ein, wenn etwas wartet.
- **Gespräche haben Vorrang.** Spricht der User in einem Fachthread, bekommt dieser keine Umsetzungsarbeit dazwischen. Die geht in einen eigenen Arbeitsthread, und der Fachthread bleibt offen.

## Qualität und Bordmittel

Vorgaben des Users vom 2027-01-01:

- **Qualität vor Menge bei 3D.** Die Modelle müssen den Detailgrad der gemalten Vorlagen erreichen. Jedes Modell wird in der Nahaufnahme neben der Vorlage geprüft, bevor das nächste beginnt.
- **Grafik auf dem Stand von 2027.** Der bisherige Stand wirkt auf den User wie ein Spiel aus den 2000ern. Er will deutlich realistischere, viel feiner ausgearbeitete Modelle, auch bei einfachen Dingen wie Absperrungen. Jeder Bereich baut erst eine kleine Referenzecke, bis sie ihn überzeugt, und überträgt das danach.
- **Realismus geht vor.** Verbindlich ist `technik/qualitaet-modelle.md`: eigene Materialien, high poly, gebackene Karten, Maßstab Helldivers. Main nimmt kein Aussehen mehr selbst ab, das entscheidet der User am Musterstück. [User, 2027-01-02]
- **Erst Vorlagen ansehen, dann bauen.** Mindestens 20 echte Fotos je Thema, das gilt für alle gestalterischen Aufträge. [User, 2027-01-02]
- **Tutorials selbst suchen.** Wer bei einer Technik unsicher ist, sieht sich zuerst Videos und Anleitungen an. Browser und Ardia sind dauerhaft freigegeben. [User, 2027-01-02]
- **Materialien auf höchstem Niveau.** Jede Oberfläche soll eigen wirken. Gummi, Zink, Stein, Lack und Stahl bekommen eigene Grundmaterialien, Masken setzen Abrieb und Schmutz dort, wo sie wirklich entstehen. Kein Glanz auf trockenen Flächen.
- **Modular bauen, an möglichst vielen Stellen.** Bewuchs, Pilze, Wurzeln und Anbauteile sind eigene Teile, damit kein Stück dem anderen gleicht.
- **Die Welt bewegt sich.** Pflanzen, Stoffe, Kapseln und Schwebewesen leben auch ohne den Spieler und reagieren auf ihn.
- **Zuerst Unreal, dann selbst bauen.** Gibt es ein passendes Werkzeug in Unreal und erlaubt die Lizenz es, wird es benutzt.

## Arbeit auf Rechner verteilen

Vorgabe des Users vom 2027-01-01: Threads und Prüfungen laufen auf mehreren Rechnern verteilt. Vor jedem Start vergleicht Main die Auslastung. Kein Agent durchsucht ganze Festplatten, Quellcode der Engine wird einzeln im Netz nachgelesen.

## Wer macht was

Vorgabe des Users vom 2027-01-01: Claude sparsam einsetzen und die Arbeit auf mehrere Modelle verteilen.

| Arbeit | Modell | Stufe |
| --- | --- | --- |
| 3D-Modelle, Welt, Bäume, Gegner | GPT 6.3 Astra | High, für einfache Teile Medium |
| Concept Art, Karte, Teilelisten | GPT 6.3 Astra | Medium bis High |
| Programmieren nach klarem Auftrag | Gemini 4 Neon | High |
| Gegenprüfung von Code | GPT 6.3 Astra | High |
| Main, schwierige Technik, Gespräche zu Gestaltung und Story | Claude Opus | so wenig wie möglich |

**Übergang seit 2. Januar 2027, 05:40 Uhr: zuerst Gemini Neon, und nur Neon.** Der User will das Limit von Neon so weit wie möglich aufbrauchen. Astra ist wieder verfügbar, bleibt aber vorerst aus. Das gilt für alle Threads außer Main, auch für 3D, Concept Art und Gegenprüfungen, und geht der Tabelle oben und dem Text der stündlichen Kontrolle vor. [User]

- Gegenprüfungen macht ein frischer Neon-Thread, nie der Autor. Main prüft jeden Fund am Code nach.
- Ist das Limit von Neon erreicht, pausieren die Threads und laufen später von selbst weiter. Dringendes geht dann an Astra. [Main]
- **2. Januar, 06:24 Uhr: Limit von Neon erreicht, öffnet gegen 09:19 Uhr wieder.** Ein Versuch, vier Threads in der Pause mit Astra weiterlaufen zu lassen, scheiterte: Astra lehnt ebenfalls wegen zu vieler Anfragen ab. Alle Threads warteten und laufen seit 09:27 Uhr wieder mit Neon. T3 setzt nur fehlgeschlagene Läufe selbst fort. Endet ein Lauf trotz Limit als "fertig", muss Main ihn anstoßen. [Main]
- Der Qualitätsmaßstab bleibt. Besteht ein 3D-Modell mit Neon auch nach einer Korrekturrunde nicht, legt Main dem User den Vergleich vor und schlägt für dieses Modell Astra vor. [Main]

- **Rote Tests:** Der Code muss besser werden, nicht der Test leichter. Gelockerte Grenzen, entfernte Zähler oder umgangene Abläufe gelten nicht als Korrektur. Jede Gegenprüfung sieht gezielt danach. [Main, 2027-01-01, nach einem entfernten Zähler bei den NPC-Wegen]
- Neue Threads starten nach dieser Tabelle. Claude ist nicht mehr die Voreinstellung.
- Laufende Claude-Threads stellt Main an einem sauberen Haltepunkt um, der Thread selbst bleibt derselbe.
- Main liest bei Kontrollen nur Threads, in denen sich etwas geändert hat, und nur die letzten Nachrichten.
- Reicht ein Modell für eine Aufgabe nicht, wechselt Main es und notiert den Grund.

## Nichts geht verloren

- Jede Antwort an einen Thread schickt Main als eigene Nachricht, nicht nur als Text im Main-Thread.
- Ein Ergebnis gilt erst, wenn es in einer Datei steht. Der Thread schreibt es auf, Main prüft das bei der nächsten Kontrolle.

## Dateien

- Jeder Fachthread schreibt nur in seinen eigenen Ordner unter `_bmad-output/`. Main committet und pusht.
- Threads mit Code arbeiten in einem eigenen Worktree und Branch.
- Jeder Thread führt in seinem Ordner eine Datei `ki-und-assets.md`. Main überträgt sie in `ki-und-assets-protokoll.md`.

## Kontrolle

Übergaben wecken Main sofort. Zusätzlich schaut Main stündlich nach neuen Antworten sowie fertigen, hängenden und fehlgeschlagenen Threads.

## Feste Regeln

- `AGENTS.md`, `docs/rules.md` und `docs/rule-changes-2027-01-01.md` gelten in jedem Thread.
- Jedes KI-Werkzeug und jedes fremde Asset wird beim Eintritt ins Projekt notiert.
- Das Repo ist öffentlich. Vor jedem Push werden alle ausgehenden Inhalte und Commits auf Geheimnisse und private Daten geprüft.
- Kostenpflichtige Dienste, neue Konten und Installationen nur mit Freigabe des Users.
