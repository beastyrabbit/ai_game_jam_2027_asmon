# Technik: Vergleich und Empfehlung

Stand 2027-01-01. Status: **MMO mit Server und Client ist vom User vorgegeben. Engine, Serveraufbau und Hosting sind Vorschläge, die Entscheidung steht aus.**

Kennzeichnung: "Belegt" steht in der verlinkten Quelle. "Einschätzung" ist unser Schluss daraus. Im Projekt gemessen wurde bisher nichts.

## Empfehlung

| Frage | Vorschlag |
| --- | --- |
| Engine | Unreal Engine 5.8, mit Godot 4.8 als Rückweg nach dem ersten Test |
| Zielplattform | Windows-Programm als ZIP auf itch.io |
| Mehrspieler | MMO mit zentralem Server. Eine Karte für alle, erstes Ziel 300 Spieler, Test bis 1.000 |
| Server | Eigenes Programm in Rust, unabhängig von der Engine. Liegt auch im ZIP für das Spiel ohne Internet |
| Hosting | Entwicklung zu Hause, zur Veröffentlichung ein Mietserver für etwa 24 bis 47 € im Monat |
| Bauen | Spiel auf dem Windows-PC, Server auf Linux |
| Testen | Auf einem Windows-PC mit Nvidia-Karte |
| 3D-Modelle | Blender auf dem Mac, Übergabe an Unreal |

Stärkste Alternative: Godot 4.8. Es ist die bessere Wahl, wenn schnelles, paralleles Arbeiten vieler Agents wichtiger ist als das Aussehen.

## Engine: warum jetzt Unreal

Das Council ist uneinig: Zwei Mitglieder wählen Godot, eines Unreal. Alle drei sagen, dass Unreal bei Dschungel, Animation und Trailer vorn liegt. Die beiden Stimmen für Godot begründen sich vor allem mit dem schnelleren Arbeiten der KI-Agents.

Wir empfehlen trotzdem Unreal, weil die Vorgaben des Users dafür sprechen:

- Ausdrücklich verboten sind eine billig aussehende Welt, schlechte Monster und Animationen und schwammige Steuerung. Genau dort hat Unreal den Vorsprung.
- Die öffentliche Abstimmung läuft nur über den Trailer.
- Mit [Lyra](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-in-unreal-engine) gibt es ein fertiges Shooter-Grundgerüst als Ausgangspunkt.
- Die Spielerzahl hängt am eigenen Server und nicht an der Engine. Er bleibt auch bei einem Wechsel zu Godot erhalten.

Nachteile:

- Karten und Modelle sind Binärdateien. Agents können sie nicht gleichzeitig bearbeiten. Logik kommt deshalb in C++ und Datendateien, und jede Karte hat immer nur einen Bearbeiter.
- Windows-Versionen entstehen nur auf dem Windows-PC. Das wird zum Engpass.
- Ein leeres Spiel belegte in Version 5.3 schon 234 MB von 512 MiB. Für 5.8 müssen wir das sofort messen.
- Spiel und Server teilen keinen Code. Kollision und Laufwege müssen aus Unreal an den Server übergeben werden.
- Das [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016?lang=en) ist mit "Allows usage with AI: No" gekennzeichnet. Was das für unsere Agents heißt, muss vor der Nutzung geklärt sein.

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

Vorgabe des Users vom 2027-01-01: ein echtes MMO mit Server und Client, möglichst alle Spieler auf einer Karte, deutlich mehr als 40. Allein muss es trotzdem komplett spielbar sein. Dieser Abschnitt beruht auf eigener Recherche und einem Council aus drei KI-Modellen, die unabhängig voneinander online gesucht haben.

### So machen es andere

| Spiel | Spieler | Wie |
| --- | --- | --- |
| PlanetSide 2 (Shooter) | [1.158 in einer Schlacht](https://www.planetside2.com/news/world-record-breaking-pts-event) | Zur Technik fanden wir keine Quelle vom Entwickler |
| WoW Classic | [rund 1.500 auf einem Haufen](https://news.blizzard.com/en-gb/world-of-warcraft/23504702/engineer-s-workshop-recreating-the-ahn-qiraj-war-effort) | Weniger und seltenere Bewegungsdaten. Im Alltag trotzdem Kartenkopien |
| New World | [2.500 je Welt](https://aws.amazon.com/blogs/gametech/the-unique-architecture-behind-amazon-games-seamless-mmo-new-world/) | Mehrere Server teilen sich eine Welt |
| EVE Online | [6.557](https://www.ccpgames.com/news/2020/eve-online-breaks-two-guinness-world-records-tm-titles-in-one-day-with) | [Die Zeit läuft langsamer](https://www.eveonline.com/news/view/introducing-time-dilation-tidi), für Shooter unbrauchbar |
| BitCraft | [starke Ruckler bei 500 bis 700 je Region](https://zencastr.com/z/TEsVoQVS), laut Chef des Studios | Viele Regionen ergeben eine Welt |
| Tabula Rasa | keine belegte Zahl gefunden | [Nummerierte Kartenkopien](https://www.playtabularasaonline.com/index.php?pg=starters-guide_common-questions-faq) |

Selbst nachgeprüft ist davon nur die Zahl zu PlanetSide 2. Die übrigen Angaben stammen aus der Recherche des Councils. Ein mit KI gebautes MMO mit gemessenen echten Spielerzahlen hat niemand gefunden. Am nächsten kommt ein [Hobbyserver](https://github.com/justynroberts/mmo-world#measured-results): 1.000 kämpfende Bots brauchten nach eigener Messung 52 % eines Kerns und 258 Mbit/s, mit einzelnen Aussetzern.

Das gemeinsame Muster: Der Server schickt nicht jedem alles. Nahe Figuren bekommen häufige Updates, ferne seltene, und große Mengen in der Ferne werden zusammengefasst.

### Ziel

**Eine durchgehende Karte für alle. Erstes Ziel 300 Spieler gleichzeitig, getestet wird bis 1.000.** Alle drei Council-Mitglieder kamen unabhängig auf 300 als realistisch. Beim hohen Ziel nannten sie 500 bis 1.000. Das sind Schätzungen.

Eine zweite Kopie der Karte öffnet nur, wenn die im Test gemessene Grenze erreicht ist. Dungeons bleiben eigene Kopien mit 3 oder 6 Spielern.

Die frühere Grenze von 100 ist verworfen. Sie stammte aus einem einzelnen Projekt, das die Daten nicht nach Entfernung staffelt.

| Spieler | Datenmenge des Servers (Schätzungen des Councils) |
| --- | --- |
| 300 | 29 bis 42 Mbit/s |
| 600 | 57 bis 84 Mbit/s |
| 1.000 | 95 bis 140 Mbit/s |

Im Gedränge bremst vermutlich zuerst die Grafik beim Spieler. Deshalb werden nur die nächsten Figuren voll animiert, entfernte vereinfacht.

### Wer macht was

| Spiel beim Spieler | Server |
| --- | --- |
| Eigene Bewegung, Schüsse und Trefferprüfung, damit sich alles sofort anfühlt | Prüft Tempo, Feuerrate, Munition und Reichweite |
| Effekte, Ton, umfallende Gegner, Tiere, Schlachten im Hintergrund | Leben und Ziele der Gegner, Schaden, Beute, Quests, Fortschritt, Außenposten |

Zwei der drei Mitglieder empfehlen, Treffer beim Spieler zu prüfen. Das dritte will jeden Treffer auf dem Server nachrechnen. Für ein Spiel ohne Kampf gegen andere Spieler reicht die erste Lösung. Nachteil: Schummeln wird leichter.

### Wenn der Server ausfällt oder niemand online ist

- **Niemand online:** Das Spiel läuft normal auf dem Server. Alle Pflichtaufgaben müssen allein schaffbar sein, Gegner passen sich der Zahl der Spieler an.
- **Server aus:** Derselbe Server liegt als Programm im ZIP. Erreicht das Spiel den zentralen Server nicht, startet es ihn auf dem eigenen PC, nur für diesen Spieler und ohne Internet. So können auch die Organisatoren alles prüfen.
- **Ausfall mitten im Spiel:** Das Spiel meldet den Abbruch und bietet erneutes Verbinden oder Offline an.
- Die Offline-Figur ist von der Online-Figur getrennt. Sonst könnte jeder seine Online-Figur fälschen.

### Hosting

| Ort | Kosten im Monat | Reicht es? | Risiko für das private Netz |
| --- | --- | --- | --- |
| Eigener Server zu Hause | 0 € | Für Entwicklung und Tests ja, für 300 Spieler nicht | Hoch: Ein Angriff kann den ganzen Anschluss lahmlegen, und eine Lücke im Server liegt nah am privaten Netz |
| [Oracle Always Free](https://docs.oracle.com/en-us/iaas/Content/FreeTier/freetier_topic-Always_Free_Resources.htm) | 0 € | Vielleicht: 2 Kerne, 12 GB, 10 TB. Oft ist nichts frei, und ungenutzte Server werden zurückgenommen | Keins |
| [Railway](https://docs.railway.com/reference/pricing/plans) | Allein für Daten etwa 440 bis 610 € bei dauerhaft 300 Spielern | Nein, [kein UDP von außen](https://station.railway.com/feedback/udp-inboud-connections-9f036ffc) | Keins |
| [OVH VPS-4](https://www.ovhcloud.com/de/vps/) | ab 23,75 € mit MwSt., Laufzeit dafür ungeklärt | Vermutlich: 8 geteilte Kerne, 3 Gbit/s, Daten ohne Limit, Schutz vor Angriffen | Keins |
| [netcup RS 2000](https://www.netcup.com/en/server/root-server/rs-2000-g12.5-iv-24m-eu) | 46,81 € mit MwSt. bei einem Monat Laufzeit | Am sichersten: 8 eigene Kerne, 2,5 Gbit/s | Keins |

**Vorschlag:** Zu Hause entwickeln und testen, ohne den Server öffentlich erreichbar zu machen. Zur Veröffentlichung für einen Monat mieten. Der Lasttest entscheidet, ob der kleinere Server reicht.

## 3D-Modelle und Animationen

1. Bild oder Concept Art wird mit einem Generator zum 3D-Modell.
2. Blender bereinigt das Modell, verkleinert es und prüft das Skelett.
3. Unreal importiert das Modell. Animationen werden dort auf das gemeinsame Skelett übertragen.

Zu beachten:

- **Hunyuan3D 2.1 nicht verwenden.** Die [Lizenz](https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1/blob/main/LICENSE) schließt EU, Großbritannien und Südkorea aus.
- Meshy kostet laut [Drittquelle](https://martinolszanecki-dot.github.io/ai3dtracker/tools/meshy/) 20 US-Dollar im Monat und liefert Skelett und Animationen mit. Preis und Rechte müssen vor einem Kauf beim Anbieter geprüft werden.
- Die [Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) ist frei (CC0). Belegt sind nur Pistolen-Animationen. Gute Gewehr-Animationen sind eine offene Lücke.

## Größte Risiken der Empfehlung

1. **Tempo.** Unreal bremst die parallele Arbeit der Agents, und nur ein Rechner baut die Windows-Version.
2. **Platz im ZIP.** Engine, Modelle, Musik und Sprache müssen zusammen unter 512 MiB bleiben.
3. **Server.** Er ist der größte eigene Baustein und muss früh unter Last laufen.
4. **Gedränge.** Viele Spieler und Gegner an einem Ort können die 60 Bilder pro Sekunde kosten.
5. **Öffentlicher Betrieb.** Angriffe, Schummeln, Datensicherung und Ausfälle sind unsere Aufgabe.

## Erster Test nach der Entscheidung

Eine Dschungellichtung in Unreal mit einer Waffe und animierten Gegnern, dazu ein kleiner Server mit 500 Gegnern und erst 300, dann 1.000 Bots auf einem Haufen. Es entstehen keine Kosten. Bestanden ist der Test bei 300 Bots, wenn alles zugleich gilt:

- Mindestens 60 Bilder pro Sekunde in 1080p auf dem Windows-PC.
- Der Server braucht in 99 % der Fälle weniger als 50 ms je Schritt und höchstens 150 kbit/s je Spieler.
- Schießen und Aussehen überzeugen den User, auch mit 100 ms künstlicher Verzögerung.
- Das leere Spiel bleibt als ZIP unter 250 MB.
- Ohne zentralen Server läuft das Spiel allein weiter.

Scheitern Bildrate, Größe oder Bauen an Unreal, wechseln wir zu Godot, bevor Inhalte entstehen. Der Server bleibt. Wie viele Spieler am Ende auf die Karte passen, bestimmt das Ergebnis mit den Bots.

Dafür nötig: Freigabe für Unreal 5.8 und Visual Studio auf dem Windows-PC.

## Offen

- Standort des Servers: Europa oder USA. Davon hängt die Verzögerung für die meisten Spieler ab.
- Wie lange der Server nach dem Jam laufen soll.
- Mindestanforderungen an den PC stehen erst nach dem Test fest.
- Generator für die 3D-Modelle und Quelle für Gewehr-Animationen.
