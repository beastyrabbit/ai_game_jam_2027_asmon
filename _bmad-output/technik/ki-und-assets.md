# KI-Werkzeuge und Assets: Technik

## KI-Werkzeuge

| Seit | Werkzeug und Modell | Wofür | Ergebnis im Spiel |
| --- | --- | --- | --- |
| 2027-01-01 | Claude Code (Claude Opus 5.6) | Recherche und Vergleich von Engine, Mehrspieler und Hosting | nein |
| 2027-01-01 | GPT-6.3 Astra, Claude Opus 5.6 und Gemini 4 Neon | Zwei Runden: unabhängige Recherche, danach Prüfung des Plans | nein |
| 2027-01-01 | Gemini 4 Neon | Recherche zu Communitys, Videos und MMO-Baukästen | nein |
| 2027-01-01 | Claude Code (Claude Opus 5.6) | Code der Testszene in `game/`, Platzhalter-Töne per eigenem Skript erzeugt (`game/tools/make_sounds.py`) | ja, Platzhalter |
| 2027-01-01 | Google Antigravity (Gemini 4 Neon) | C++-Umsetzung Auftrag 1 (Packskript, Paket-Einstellungen, Tests), Auftrag 2 (graue Räume, Sperren), Auftrag 3 (NavMesh-Laufwege, Gegner-Regeln, Tests), Auftrag 6a (allgemeiner Headless-Import + Manifest), Auftrag 5 (Server/Lasttest), Auftrag I1 (Kampf-Interface „Linie“ in Slate, Lokalisierung, Tests), Auftrag I2 (Karte & Minimap mit automatischem Ebenenwechsel, Zoom Planet→Minimap, Tests), Auftrag I3 (Hauptmenü mit Pendelmarken, Escape-Menü, Einstellungen über `UGameUserSettings`, 15-s-Display-Bestätigung, Mitwirkende aus `credits.txt` + `check_credits.py`, Controller/Tastatur/Maus-Steuerung, Unstuck-Serverprüfung, Session-Anbindung & Tests), Auftrag W1 (Welt-/Pflanzen-Import-Manifest, `OutpostScene` mit HISM-Instanzierung, LOD/minLOD, Grauklotz-Rückfall, Sperren-Kopplung, Hofzustand-Replikation, Ringe/Spindel & Tests), Auftrag W2 (`OutpostEvents`: `luke_oeffnen`, `raeumer_schieben`, `uhr_starten`, `glocke_schlagen`, `boden_brechen`, replizierte Serverzeit & Tests), Auftrag 8 (`OutpostSave`/`OutpostSession`: Spielen ohne Server, getrennte Offline-/Online-Spielstände mit SHA-1/Backup, kontoloser Schlüssel, 30-s-Neuverbindung & Tests), Auftrag I4a (`items.json`, `OutpostItems`, `OutpostInventory`: serverautoritative Raster-Tasche, 5 Boxen, Ausrüstung mit Gewichtsklassen-Punktregel, Waffen-/Rüstungs-Umbau, manuelle Seele mit persistenten 3 Boni, persönliche 6-Stufen-Beute, Schredder & Tests), Auftrag I4b (`OutpostInventoryUi`, `inventory_ui.json`, verschiebbare Fenster Figur/Tasche/Boxen/Ansehen, On-Demand-3D-Vorschau mit gemaltem Rückfall, 1,1-s-Halteknopf, Controller-Raster-Verschieben & Drehen, prozedurale Platzhalter-Umrisse & Tests), `OutpostInputRouter` (zentrale Eingabeklasse mit Kombinationen/Chords, Kurz-/Lang-Unterscheidung, getrennten Sticks, Spieleingabe-Reset & Tests), Auftrag 9 (`OutpostLift`: Nest-Aufzug mit `UpdateBasedMovement`, deterministischem Pfad aus Serverzeit, Türen-Sicherheitsinvariante, Geschosswechsel `nest_aufzug`→`raum5_porter`, Begleiter-/Nachzügler-/Recovery-Logik, Gruppen-Isolation & Tests), Auftrag Q1 (datengetriebenes Quest- & Dialogsystem `OutpostQuest.*`, `OutpostQuestController.*`, `OutpostDialog.*`, `quests.json`, `dialog.json`, Große Welle, Mehrspieler/Replikation/Save-Anbindung, Gegenprüfungs-Korrekturen, Questbuch-/Tracking-Schnittstelle & Headless-End-to-End-Tests), Auftrag L1 (lebendige Welt `OutpostNpc.*`, `npcs.json`, Arbeiter mit `fertig.json`-Arbeitsplätzen, kämpfende Patrouillen mit Ersatz, LOD & 30-Minuten-Zeitraffer-Test), Auftrag 4 (`OutpostAttack.*`, `attacks.json`, datengetriebene Grundformen Kreis/Kegel/Linie/Ring mit Server-Einschlagzeitpunkt und Client-Entscheidung/Grobprüfung, Spucker, Hirte mit Stab/goldenem Strahl/zerstörbarer Bernsteinkapsel und Wiederbelebung/Zerlegen, Schütze mit Deckung/Stellungswechsel/angekündigten Linien-Schüssen, Gruppenverhalten mit Angreifer-Obergrenze/Flankieren/Schleichen, 5. datengetriebene Beispielform `spitter_caustic`, Bordmittel-Prüfung & Tests) sowie Python-Prüfskript für `graybox.json` | ja |
| 2027-01-01 | GPT Image 2.6 Sunburst (`gpt-image-2.6-sunburst`) | Gemalte Gegenstandsbilder für Figur/Tasche/Boxen/Ansehen in `game/Content/Data/Inventory/` (verkleinert übernommen aus `interface/ausruestung-2`, `fenster`, `fenster-2`; gesperrte Anbauteile aus `ansehen/teile` nicht übernommen) | ja, vorläufig |

## Fremde Assets, Code und Bibliotheken

| Name | Quelle | Lizenz | Wofür |
| --- | --- | --- | --- |
| Libre Franklin (`LibreFranklin[wght].ttf`) | github.com/google/fonts (`ofl/librefranklin`) | SIL Open Font License 1.1 (`game/Content/Fonts/OFL.txt`, © 2020 The Libre Franklin Project Authors) | Schriftart des Kampf-Interfaces „Linie“ (Auftrag I1) und Menü-Fließtext (Auftrag I3) |
| Rokkitt (`Rokkitt[wght].ttf`) | github.com/google/fonts (`ofl/rokkitt`) | SIL Open Font License 1.1 (`game/Content/Fonts/OFL-Rokkitt.txt`, © 2016 The Rokkit Project Authors) | Schriftart für Menü-Überschriften, Listenpunkte und Tastenkappen (Auftrag I3) |

Vorgemerkt, falls der User zustimmt:

| Name | Quelle | Lizenz | Wofür |
| --- | --- | --- | --- |
| Unreal Engine 5.9 | github.com/UnrealEngine/UnrealEngine | Unreal Engine EULA | Engine |
| Lyra | Epic Games | Unreal Engine EULA, vor Nutzung prüfen | Shooter-Grundgerüst, muss als Wiederverwendung angegeben werden |
| Open World Server | github.com/Dartanlla/OWS | MIT | Figuren speichern, Kartenkopien starten |
| ActorPhasing | github.com/Paratus/ActorPhasing_UE5 | MIT | Phasen am Outpost und getrennte Gruppen im Nest |
| Godot 4.8 | godotengine.org | MIT | Engine, falls Unreal den ersten Test nicht besteht |
