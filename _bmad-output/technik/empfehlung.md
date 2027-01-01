# Technik: Vergleich und Empfehlung

Stand 2027-01-01. Status: **Client und fester Server sind vom User vorgegeben. Engine und Serveraufbau sind Vorschläge, die Entscheidung steht aus.**

Kennzeichnung: "Belegt" steht in der verlinkten Quelle. "Einschätzung" ist unser Schluss daraus. Im Projekt gemessen wurde bisher nichts.

## Empfehlung

| Frage | Vorschlag |
| --- | --- |
| Engine | Godot 4.8 mit C# |
| Zielplattform | Windows-Programm als ZIP auf itch.io |
| Mehrspieler | MMO mit festem Server. Bis zu 100 Spieler je Kartenkopie, Dungeons mit fester Zahl |
| Server | Eigenes C#-Programm, unabhängig von der Engine. Liegt auch im ZIP, damit man allein und ohne Internet spielen kann |
| Hosting | Ein Mietserver für etwa 31 bis 47 € im Monat, bei Andrang ein zweiter |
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

Vorgabe des Users vom 2027-01-01: ein MMO wie WoW, mit Client und festem Server. Dungeons haben eine feste Spielerzahl, die offene Welt soll deutlich mehr als 40 Spieler tragen. Der frühere Vorschlag mit einem Spieler-PC als Gastgeber ist damit verworfen.

### Aufbau

| Teil | Aufgabe |
| --- | --- |
| Client (Godot, C#) | Grafik, Ton, Bedienung. Zeigt die eigene Bewegung sofort an und gleicht sie mit dem Server ab |
| Weltserver (eigenes C#-Programm ohne Engine) | Entscheidet über Bewegung, Treffer, Gegner, Beute und Quests. Ein Prozess je Kartenkopie |
| Verteiler | Meldet Spieler an und schickt sie auf eine Karte mit Platz oder in einen Dungeon |
| Datenbank (PostgreSQL) | Speichert Figuren, Ausrüstung und Fortschritt |

Client und Server benutzen denselben Code für Bewegung und Spielregeln. Das ist der Grund für C# auf beiden Seiten.

### Spielerzahlen als Startwerte

| Ort | Spieler | Verhalten |
| --- | --- | --- |
| Offene Welt | bis 100 je Kartenkopie | Ist eine Kopie voll, öffnet der Verteiler die nächste. Freunde können in dieselbe Kopie wechseln |
| Dungeon | fest 3 oder 6 | Eigene Kopie je Gruppe, dazu ein einfacher Modus für einen Spieler |
| Raid | fest 40 | Technisch kleiner als eine volle Karte. Ob der Inhalt in den Jam passt, ist eine andere Frage |

### Warum 100 je Karte

- Ein anderes Projekt hat seinen eigenen C++-Server mit Bewegung, Kampf, Gegnern und Speichern [mit 25 bis 200 simulierten Spielern gemessen](https://github.com/unemployedcatNZ/Miravelle/blob/f6f76721e08fe95dc1b7354ef6d4ef8b1f6b0e60/docs/LOAD_TEST.md). 100 Spieler auf einem Haufen liefen stabil mit 20 Schritten pro Sekunde und brauchten 0,37 Prozessorkerne und 40 Mbit/s. Bei 150 gab es erste Aussetzer, bei 200 brach es ein. Verteilt über die Karte liefen auch 200. Es war ein kurzer Test auf einem einzelnen PC, und nur etwa 5 % der Figuren kämpften.
- Teuer ist also nicht die Zahl der Spieler, sondern wie viele sich gegenseitig sehen. Der Server schickt jedem nur, was in seiner Nähe ist.
- Ein [Rust-Server mit Godot-Client](https://github.com/justynroberts/mmo-world#measured-results) hielt nach eigener Messung 2.000 Bots auf einem Kern, wobei jeder höchstens 64 andere sah. Das ist ein Hobbyprojekt, unabhängig geprüft ist die Zahl nicht.
- Für einen C#-Server mit 100 Spielern auf einer Karte haben wir keine Messung gefunden. Ein [.NET-Shooter](https://github.com/Mathuverse/netcode-arena/blob/HEAD/docs/perf/README.md) hielt 200 Spieler mit 54 % eines Kerns, aber verteilt auf 25 Räume zu je 8.

### Allein spielen und Serverausfall

Zwei Vorgaben bleiben: Das Spiel muss allein durchspielbar sein, und die Organisatoren müssen es [aus dem ZIP prüfen können](../../docs/rules.md). Deshalb liegt der Weltserver mit im ZIP. Beim Offline-Spiel startet er auf dem eigenen PC, nur für diesen Spieler. Es bleibt ein einziges Spiel mit denselben Regeln.

- Die Online-Figur liegt auf dem Server, die Offline-Figur auf dem eigenen PC. Sie bleiben getrennt, sonst könnte jeder seine Online-Figur beliebig verändern.
- Fällt der Server aus, kann man offline spielen, aber nicht mit der Online-Figur.
- Anmeldung ohne Konto: Das Spiel legt beim ersten Start einen geheimen Schlüssel an. Eine Anmeldung bei Epic oder anderen entfällt damit.

### Kosten

- Ein [netcup VPS 2000](https://www.netcup.com/en/server/vps) mit 8 geteilten Kernen kostet 30,96 € im Monat mit MwSt.
- Ein Server mit 8 fest zugeteilten Kernen (RS 2000) kostet laut [Drittquelle](https://netcupvoucher.com/blog/netcup-pricing-2026) 39,33 € netto bei einem Monat Laufzeit, also rund 47 € mit MwSt. Für einen Spielserver ist er die bessere Wahl. Den Preis vor der Bestellung beim Anbieter prüfen.
- Einschätzung: 300 bis 600 gleichzeitige Spieler je Server. Rechnung: 6 Kerne für Karten, 2 für Datenbank und System, je Karte 1 bis 2 Kerne. Das muss ein Lasttest bestätigen.
- Ab 2 bis 3 TB Datenverkehr in 24 Stunden drosselt netcup laut Drittquelle auf 200 bis 300 Mbit/s. Das reicht dann noch für etwa 5 bis 7 volle Karten, auf denen alle beieinanderstehen.
- Kommt mehr Andrang, mieten wir einen zweiten Server dazu. Ist alles voll, zeigt das Spiel eine Warteschlange und bietet das Offline-Spiel an.

### Geprüfte Alternativen für den Server

| Lösung | Warum nicht zuerst |
| --- | --- |
| Godot selbst als Server | Ein [Studio](https://forum.godotengine.org/t/our-experience-building-an-mmo-tech-demo-with-godot-4-4-1-net-c/134348) hatte auf 2 Kernen ab 80 bis 100 simulierten Spielern Abstürze der Verbindungen. Mit eigener Netzwerkschicht blieb der Server stabil |
| Unreal-Server | [100 Spieler ergaben 15 bis 20 Bilder pro Sekunde auf dem Server](https://bormor.dev/posts/iris-one-hundred-players/), auf 2 Kernen und ohne Kampf erwähnt. Die schnellere Technik dahinter (Iris) nennt Epic noch [experimentell](https://dev.epicgames.com/documentation/en-us/unreal-engine/introduction-to-iris-in-unreal-engine). Dazu kommt der selbst gebaute Engine-Quellcode |
| [SpacetimeDB](https://github.com/clockworklabs/SpacetimeDB) | Datenbank und Server in einem, Grundlage des MMOs BitCraft, mit [Godot-Anbindung](https://github.com/clockworklabs/spacetimedb/blob/master/docs/docs/00100-intro/00300-tutorials/00500-godot-tutorial/index.md). Für Shooter fanden wir keine Messung. Vorausberechnung und faire Treffer müssten wir vermutlich selbst bauen |

### Ändert das die Engine?

**Nein, Godot bleibt die Empfehlung.** Vorher stand hier, dass ab 40 Spielern mehr für Unreal spricht. Das galt für die eingebauten Server der Engines. Mit einem eigenen Server hängt die Spielerzahl nicht mehr an der Engine, und der Vorteil von Unreal fällt weg. Dafür kann Godot denselben C#-Code wie der Server nutzen, Unreal arbeitet mit C++.

Unreal bleibt die bessere Wahl, wenn das Aussehen am wichtigsten ist.

Der Preis dieser Lösung: Bewegung, Kollision, Wegfindung und Treffer auf dem Server liefert keine Engine mit. Wir bauen sie selbst, mit freien Bibliotheken als Grundlage.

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
3. **Server.** Er ist der größte eigene Baustein. Scheitert er, fehlt der Kern des Spiels. Deshalb testen wir ihn zuerst.
4. **Schießen über das Internet.** Der Server entscheidet über Treffer, und jede Verzögerung ist spürbar. Der Client muss Schüsse sofort zeigen, der Server muss die Verzögerung fair ausgleichen.
5. **Öffentlicher Server.** Angriffe, Schummeln, Datensicherung und Ausfälle sind unsere Aufgabe. Der Server speichert Daten von Spielern, das müssen wir auf der Spielseite offenlegen.
6. **Schussgefühl.** Keine Engine liefert es fertig. Es entsteht durch viele kurze Versuche, und die gehen mit Godot nach unserer Einschätzung am schnellsten.

## Erster Test nach der Entscheidung

Ein Raum, eine Waffe, 100 aktive Gegner und 100 simulierte Spieler. Der Server läuft auf einem eigenen Linux-Rechner, das Spiel auf dem Windows-PC. Es entstehen keine Kosten. Bestanden ist der Test, wenn alles zugleich gilt:

- Der Server hält 20 Schritte pro Sekunde, auch wenn alle auf einem Haufen stehen.
- Das Spiel läuft in 1080p dauerhaft mit mindestens 60 Bildern pro Sekunde.
- Das Schießen fühlt sich für den User gut an, auch mit 100 ms künstlicher Verzögerung.
- Ohne Server startet das Offline-Spiel.

Scheitert der Server, senken wir die Spielerzahl je Karte oder schreiben ihn in Rust. Scheitern Bildrate oder Schussgefühl an Godot, wechseln wir zu Unreal, bevor Inhalte entstehen.

Dafür nötig: Freigabe für Godot 4.8 (.NET-Version) samt Exportvorlagen und [.NET 10](https://docs.godotengine.org/en/stable/tutorials/scripting/c_sharp/c_sharp_basics.html) auf einem Linux-Rechner und für das Starten der Testversion auf dem Windows-PC.

## Offen

- Standort des Servers: Europa oder USA. Davon hängt die Verzögerung für die meisten Spieler ab.
- Wie lange der Server nach dem Jam laufen soll.
- Mindestanforderungen an den PC stehen erst nach dem Test fest.
- Generator für die 3D-Modelle und Quelle für Gewehr-Animationen.
