# Technik: Vergleich und Empfehlung

Stand 2027-01-01. Status: **Vorschlag, der User hat noch nicht entschieden.**

Kennzeichnung: "Belegt" steht in der verlinkten Quelle. "Einschätzung" ist unser Schluss daraus. Im Projekt gemessen wurde bisher nichts.

## Empfehlung

| Frage | Vorschlag |
| --- | --- |
| Engine | Godot 4.8 |
| Zielplattform | Windows-Programm als ZIP auf itch.io |
| Mehrspieler | Offene Karten, zum Start für bis zu 8 Spieler. Fremde kommen automatisch dazu. Ein Spieler-PC ist Gastgeber, Epic Online Services vermittelt. Ohne Verbindung läuft dasselbe Spiel allein weiter |
| Hosting | Zum Start kein eigener Spielserver. Der Code bleibt so getrennt, dass einer später möglich ist |
| Bauen | Automatisch auf einem Linux-Rechner |
| Testen | Auf einem Windows-PC mit Nvidia-Karte, zusätzlich auf einem Linux-Rechner mit AMD-Karte |
| 3D-Modelle | Blender auf dem Mac, Übergabe als GLB-Datei |

Stärkste Alternative: Unreal Engine 5.8. Sie ist die bessere Wahl, wenn das Aussehen wichtiger ist als schnelles, paralleles Arbeiten der Agents.

## Vergleich

| | Godot 4.8 | Unreal 5.8 | Browser (Three.js) | Spawn 7 | Unity 6 |
| --- | --- | --- | --- | --- | --- |
| Windows-Version von Mac oder Linux | Ja | Offiziell nicht vorgesehen | Entfällt | Entfällt | Vom Mac, aber nur mit der Mono-Variante |
| Arbeit mit Agents | Sehr gut: Szenen und Code sind Text | Mittel: Code ist Text, Karten und Blueprints sind binär | Sehr gut | Gut: Code über Git | Mittel bis gut |
| Bildqualität ohne viel Zusatzarbeit | Mittel bis gut | Am besten | Mittel | Mittel, viel selbst zu bauen | Gut |
| Viele Gegner | Machbar mit vereinfachten Figuren in der Ferne | Machbar, mit demselben Trick | Unsicher | Unsicher | Nicht näher geprüft |
| Eigener Platzbedarf im ZIP | Klein | Rund die Hälfte des Limits | Klein | Kein ZIP nötig | Nicht näher geprüft |
| Allein spielbar ohne Server | Ja | Ja | Ja | Nein | Ja |

Die Zeilen zu Agents, Bildqualität und vielen Gegnern sind Einschätzungen auf Basis der Belege unten.

## Belege je Option

### Godot 4.8

- Erschienen am 2026-12-10 ([Veröffentlichungen](https://github.com/godotengine/godot/releases)).
- Windows-Versionen entstehen mit einem einzigen Befehl und ohne Bildschirm ([Export](https://docs.godotengine.org/en/stable/tutorials/export/exporting_projects.html), [Befehlszeile](https://docs.godotengine.org/en/stable/tutorials/editor/command_line_tutorial.html)). Die Doku nennt keine Bindung an Windows. Im Projekt ist das noch nicht ausprobiert.
- Der komplette Windows-Editor ist als ZIP 70 MB groß ([Dateien](https://github.com/godotengine/godot-builds/releases/tag/4.8-stable)). Das fertige Spielprogramm ist laut [Doku](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_windows.html) kleiner. Einschätzung: Über 440 MiB bleiben für Inhalte.
- 2.000 animierte Figuren mit Schatten liefen mit 349 Bildern pro Sekunde in 1080p ([Messung des Plugin-Autors](https://github.com/antzGames/Godot_Vertex_Animation_Textures_Plugin), Radeon RX 9060 XT). Das misst nur die Darstellung, ohne Gegnerverhalten und Treffer. Die Technik kann Animationen nicht mischen.
- Voll animierte Figuren sind deutlich teurer ([Godot-Messwerte](https://benchmarks.godotengine.org/benchmark/2026-03-09_220b0b2f7/)). Einschätzung: Nur die nahen Gegner werden voll animiert, entfernte vereinfacht.
- Im Browser gibt es nur die einfachste Darstellung, und C# funktioniert dort nicht ([Web-Export](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html)). Deshalb Windows als Ziel.

### Unreal Engine 5.8

- Epics [Anleitung zum Packen für Windows](https://dev.epicgames.com/documentation/en-us/unreal-engine/packaging-your-project) setzt einen Windows-Rechner voraus. Für Linux gibt es ein [inoffizielles Projekt](https://github.com/Ezyrath/ue-linux-win64). Es ist erst seit Oktober 2026 öffentlich, hat 4 Sterne, braucht einen selbst gebauten Engine-Quellcode und umgeht die übliche Windows-Grafikschnittstelle.
- Auf dem Windows-PC fehlen Engine und Visual Studio. Beides müsste der User freigeben. Nötig ist [Visual Studio 2022 17.14 oder 2026](https://dev.epicgames.com/documentation/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine?lang=en-US).
- Ein leeres Spiel belegte in Version 5.3 etwa 234 MB als ZIP ([Drittquelle](https://collava.app/c/renews/unreal-engine/how-to-reduce-package-size-for-unreal-engine-game-builds)). Für 5.8 fehlt eine Messung. Musik, Sprache und Modelle müssten sich den Rest teilen.
- In einer [Studie mit 70 Aufgaben](https://arxiv.org/abs/2609.23142) lösten Agents vergleichbare Aufgaben in C++ um 30 bis 43 Prozentpunkte häufiger als in Blueprints.
- Agents können den Editor über eine eingebaute Schnittstelle steuern. Sie ist [experimentell und arbeitet einen Befehl nach dem anderen ab](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-mcp-in-unreal-editor).
- Großer Vorteil: Epic bietet mit Lyra ein fertiges Shooter-Grundgerüst und mit dem [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016?lang=en) über 500 Animationen. Beides müssten wir als Wiederverwendung angeben.
- Eigene Spielserver brauchen einen [selbst gebauten Engine-Quellcode](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine). Spieler als Gastgeber gehen ohne.
- Version 5.9 kam am 2026-12-10 und kann Spiele im Browser ausgeben, aber nur [experimentell und ohne Nanite](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes?lang=en-US). Für den Jam ist das zu unsicher.

### Browser mit Three.js

- Alles ist Text, und es gibt keinen Installationsschritt.
- Volle WebGPU-Unterstützung haben etwa 87 % der Nutzer ([Übersicht](https://threejsresources.com/state-of-threejs)). Eine belastbare Messung für viele animierte Gegner haben wir nicht gefunden.
- itch.io begrenzt Browser-Spiele auf 1.000 Dateien und 500 MB entpackt ([Regeln](https://itch.io/docs/creators/html5)).
- Einschätzung: Waffen, Gegner, Animation, Karten und Werkzeuge müssten wir weitgehend selbst bauen.

### Spawn 7

- Hosting, Mehrspieler und Spielstände sind kostenlos ([Beschreibung](https://www.spawn.co/docs/spawn-7)). Agents können per Git arbeiten, eigene GLB-Modelle sind möglich ([Anleitung](https://www.spawn.co/llms-full.txt)).
- Gemessene Verzögerung mit acht Spielern: 86 ms im Mittel, bei 40 ms simulierter Leitung je Richtung ([Messung von Spawn](https://www.spawn.co/docs/spawn-7)).
- Fällt Spawn aus, ist das Spiel nicht spielbar. Das widerspricht unserer Vorgabe.
- Spawn erhält eine unwiderrufliche, unbefristete Lizenz an den Inhalten und darf Konten jederzeit ohne Grund sperren ([Bedingungen](https://www.spawn.co/terms-of-service)).
- Man soll dort keine Version bauen, die anderswo erscheint ([Nutzungsregeln](https://www.spawn.co/usage)). Das passt nicht zu einer großen Welt, die nach dem Jam weiterwachsen soll.

### Unity 6

- Vom Mac aus entstehen Windows-Versionen nur mit Mono, nicht mit der schnelleren IL2CPP-Variante ([Unity-Forum](https://discussions.unity.com/t/why-is-there-no-windows-il2cpp-build-module-for-macos-installations-of-unity/919172), [Handbuch](https://docs.unity3d.com/Manual/il2cpp-introduction.html)).
- Auf dem Mac ist Unity vorhanden, das Windows-Modul fehlt.
- Einschätzung: Für uns liegt Unity zwischen Godot und Unreal, ohne bei einer wichtigen Vorgabe klar zu gewinnen.

## Mehrspieler und Hosting

Ziel aus dem Brainstorming: "gemeinsam, aber alleine spielen". Fremde sind auf derselben Karte, man kämpft zusammen und findet manchmal eine Gruppe. Feste Gruppen mit Einladung reichen dafür nicht.

### Was für jede Variante gilt

- Das Spiel startet immer allein und lokal. Die Suche nach Mitspielern läuft im Hintergrund und hält niemanden auf.
- Fortschritt, Quests und Ausrüstung speichert jeder bei sich. Gemeinsam sind nur Karte, Gegner und Kämpfe.
- Gewechselt wird an passenden Stellen, etwa bei der Landung oder am Ausgang eines Gebäudes. Dort darf sich der Zustand der Gegner ändern.
- Startwert zum Testen: bis zu 8 Spieler auf einer öffentlichen Karte.
- Ist gerade niemand online, trifft man in keiner Variante Fremde.

### Variante A: offene Spielersitzungen

Das Spiel sucht eine offene Karte und tritt bei. Findet es keine, wird der eigene PC zum Gastgeber, und der Nächste kommt dorthin. Die [Godot-Erweiterung EOSG](https://3ddelano.github.io/epic-online-services-godot/docs/topics/multiplayer) hat diesen Ablauf fertig eingebaut (`quick_join_async`). Sie sucht standardmäßig bis zu 15 Sekunden.

### Variante B: eigene kleine Server

Auf einem Mietserver laufen mehrere Kopien der Karte. Ein Verteiler schickt jeden Spieler auf eine Karte mit freien Plätzen. Godot kann dafür [ohne Bildschirm als Server laufen](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_dedicated_servers.html).

### Variante C: bezahlte Server, die automatisch mitwachsen

Wie B, aber ein Anbieter startet Karten nach Bedarf. Edgegap verlangt [0,00115 US-Dollar je Prozessorkern und Minute plus 0,10 US-Dollar je GB](https://edgegap.com/resources/pricing).

### Vergleich

| | A: Spielersitzungen | B: eigene Server | C: automatisch wachsend |
| --- | --- | --- | --- |
| Kosten | 0 € | Etwa 31 € im Monat für geschätzt 64 bis 128 gleichzeitige Spieler | Geschätzt 2,30 US-Dollar je Stunde bei 100 gleichzeitigen Spielern |
| Aufwand | Mittel: Beitritt ist fertig, Gastgeberwechsel müssen wir bauen | Hoch: zusätzlich Serverversion, Verteiler, Überwachung und Betrieb bis zum Ende des Jams | Hoch: wie B, dazu Anbindung an den Anbieter |
| Andrang | Jeder neue Gastgeber bringt eine Karte mit | Ist alles voll, spielen Neue allein | Wächst mit, die Rechnung auch. Eine feste Obergrenze ist auf der Preisseite nicht genannt |
| Gastgeber oder Karte fällt aus | Betroffene spielen allein weiter und suchen neu | Betroffene spielen allein weiter und suchen neu | Wie B |
| Vermittlung oder Server fällt aus | Neue Beitritte gehen nicht, allein läuft alles weiter | Alle spielen allein weiter | Alle spielen allein weiter |
| Flüssigkeit für Mitspieler | Hängt vom PC und Anschluss des Gastgebers ab | Gleichmäßig | Gleichmäßig |

Allein weiterspielen nach einem Ausfall ist keine fertige Funktion. Wir müssen sie bauen und testen.

### So sind die Zahlen entstanden

- **Serverlast:** Ein Godot-Spiel mit 14 Figuren brauchte je Partie [5 % eines Prozessorkerns in der schlanken und 55 % in der vollen Version](https://github.com/bpenwell/CraterBowl/issues/166). Das war ein Sportspiel. Für unsere Karten mit vielen Gegnern rechnen wir vorsichtig mit einem halben bis ganzen Kern.
- **Variante B:** 8 Kerne tragen damit 8 bis 16 Karten zu je 8 Spielern. Ein [netcup VPS 2000](https://www.netcup.com/en/server/vps) mit 8 Kernen kostet 30,96 € mit MwSt., vermutlich der Preis bei einem Monat Laufzeit. Bei Hetzner kostet der bestellbare Tarif mit 8 Kernen [59,49 € ohne MwSt.](https://www.hetzner.com/cloud/regular-performance/), die günstigere Reihe war [nicht verfügbar](https://www.hetzner.com/cloud/cost-optimized/).
- **Variante C:** 12,5 Karten mit je einem Kern und 41 KB pro Sekunde je Spieler. Die Datenmenge stammt aus demselben Sportspiel.
- **Variante A:** Epic verlangt für Vermittlung und Weiterleitung laut [Kostenvergleich](https://accelbyte.io/blog/best-game-backend-for-real-time-multiplayer-matchmaking) nichts.

Alle Angaben zu Kapazität sind Schätzungen. Belastbar werden sie erst mit einem Test unseres Spiels.

### Empfehlung: A, mit offener Tür zu B

Wir bauen A. Die Spielregeln des Gastgebers bleiben von Grafik und Bedienung getrennt. Dann kann derselbe Code später ohne Bildschirm auf einem Server laufen. B kommt nur dazu, wenn Tests zeigen, dass Spieler-PCs oder Anschlüsse nicht reichen.

Nachteile von A:

- Geht der Gastgeber, verschwinden die anderen für einen Moment. Die Erweiterung schaltet den Gastgeberwechsel in ihrer einfachen Variante ab.
- Der PC des Gastgebers rechnet die Gegner für alle mit. Das muss bei mindestens 60 Bildern pro Sekunde passen.
- Der Gastgeber könnte schummeln. Für ein Spiel gegen Monster ist das vertretbar, solange Fortschritt lokal bleibt.
- Fremde könnten die IP-Adresse des Gastgebers sehen. Deshalb leiten wir bei offenen Karten alles über Epic. Die Erweiterung bietet dafür `ForceRelays`.
- Nötig ist ein kostenloses Entwicklerkonto bei Epic. Spieler melden sich anonym an und brauchen kein Konto.
- Die Zugangskennung des Spiels darf nicht ins öffentliche Repo.

### Ändert das die Engine?

**Nein, solange etwa 8 und höchstens 16 Spieler auf einer Karte sind.** Variante A geht mit Godot und Unreal. Für Variante B braucht Unreal einen [selbst gebauten Engine-Quellcode](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine), Godot nicht.

**Ja, wenn 40 oder mehr Spieler auf einer Karte Pflicht werden.** Dann spricht mehr für Unreal:

- Ein Ratgeber hält Godots eingebauten Abgleich für [2 bis 16 Spieler geeignet und ab 32 für problematisch](https://www.strayspark.studio/blog/godot-4-multiplayer-networking-authoritative-server). Messwerte nennt er nicht.
- In einem [Test eines Spielestudios](https://forum.godotengine.org/t/our-experience-building-an-mmo-tech-demo-with-godot-4-4-1-net-c/134348) brach ein kleiner Godot-Server bei 80 bis 100 Spielern zusammen.
- Unreal hielt auf ähnlich kleiner Hardware [100 Spieler, aber nur mit 15 bis 20 Bildern pro Sekunde auf dem Server](https://bormor.dev/posts/iris-one-hundred-players/), ohne Gegner und Kampf. Auch dort wäre das viel eigene Arbeit.

Der 40-Spieler-Raid aus der ursprünglichen Idee wäre mit Godot also ein eigenes Risiko für später.

## 3D-Modelle und Animationen

1. Bild oder Concept Art wird mit einem Generator zum 3D-Modell.
2. Blender bereinigt das Modell, verkleinert es und prüft das Skelett.
3. Godot liest GLB direkt, das empfohlene Format ([Formate](https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/importing_3d_scenes/available_formats.html)). Animationen lassen sich auf andere Skelette übertragen ([Anleitung](https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/retargeting_3d_skeletons.html)).

Zu beachten:

- **Hunyuan3D 2.1 nicht verwenden.** Die [Lizenz](https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1/blob/main/LICENSE) schließt EU, Großbritannien und Südkorea aus.
- Meshy kostet laut [Drittquelle](https://martinolszanecki-dot.github.io/ai3dtracker/tools/meshy/) 20 US-Dollar im Monat und liefert Skelett und Animationen mit. Preis und Rechte müssen vor einem Kauf beim Anbieter geprüft werden.
- Die [Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) ist frei (CC0). Belegt sind nur Pistolen-Animationen. Gute Gewehr-Animationen sind eine offene Lücke.

## Größte Risiken der Empfehlung

1. **Aussehen.** Unreal sieht schneller hochwertig aus. Die Abstimmung läuft nur über den Trailer. Mit Godot hängt mehr an Licht, Effekten und einem klaren Stil.
2. **Viele Gegner.** Darstellung, Verhalten, Treffer und Mehrspieler zusammen sind nicht gemessen.
3. **Schussgefühl.** Keine Engine liefert es fertig. Es entsteht durch viele kurze Versuche, und die gehen mit Godot nach unserer Einschätzung am schnellsten.

## Erster Test nach der Entscheidung

Ein Raum, eine Waffe und 100 gleichzeitig aktive Gegner als Windows-Version. Bestanden ist er, wenn auf dem Windows-PC in 1080p dauerhaft mindestens 60 Bilder pro Sekunde laufen und sich das Schießen für den User gut anfühlt. Fällt er durch, wechseln wir zu Unreal, bevor Inhalte entstehen.

Danach folgt der Mehrspielertest: Fremde treten automatisch bei, der Gastgeber steigt mitten im Kampf aus, und die Verbindung zu Epic wird getrennt. In jedem Fall muss das Spiel allein weiterlaufen. Dafür ist ein Epic-Entwicklerkonto nötig, das der User freigeben muss.

Dafür nötig: Freigabe für Godot 4.8 samt Exportvorlagen auf einem Linux-Rechner und für das Starten der Testversion auf dem Windows-PC.

## Offen

- Bei den Organisatoren nachfragen, ob die Vermittlung über Epic ohne Spielerkonto als Anmeldung bei einem Drittanbieter gilt. Die Regeln verlangen vorher eine Anfrage in `#submission-support`.
- Mindestanforderungen an den PC stehen erst nach dem Test fest.
- Generator für die 3D-Modelle und Quelle für Gewehr-Animationen.
