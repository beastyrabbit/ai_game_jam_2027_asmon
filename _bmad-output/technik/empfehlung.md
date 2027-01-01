# Technik: Vergleich und Empfehlung

Stand 2027-01-01. Status: **MMO mit Server und Client ist vom User vorgegeben. Engine, Serveraufbau und Hosting sind Vorschläge, die Entscheidung steht aus.**

Kennzeichnung: "Belegt" steht in der verlinkten Quelle. "Einschätzung" ist unser Schluss daraus. Gemessen ist bisher nur ein vereinfachter Lasttest des Servers, nichts davon im fertigen Spiel.

## Empfehlung

| Frage | Vorschlag |
| --- | --- |
| Engine | Unreal Engine 5.8. Keine eigene Engine |
| Zielplattform | Windows-Programm als ZIP auf itch.io |
| Mehrspieler | Eine durchgehende Karte. Ziel 300 Spieler und 3.000 Mobs, getestet bis 1.000 Spieler und 10.000 Mobs |
| Server | Eigenes Programm in Rust, liegt für das Spiel ohne Internet auch im ZIP. Festlegung erst nach einem Gegentest mit dem Server von Unreal |
| Hosting | Entwicklung zu Hause, zur Veröffentlichung ein Mietserver ab etwa 24 € im Monat, höchstens 47 € |
| Bauen | Spiel auf dem Windows-PC, Server auf Linux |
| Testen | Auf einem Windows-PC mit Nvidia-Karte |
| 3D-Modelle | Blender auf dem Mac, Übergabe an Unreal |

Stärkste Alternative: Godot 4.8. Es ist die bessere Wahl, wenn schnelles, paralleles Arbeiten vieler Agents wichtiger ist als das Aussehen.

## Wie andere Spiele es machen

### Server

| Spiel | Welt | Mobs | Quelle |
| --- | --- | --- | --- |
| Tabula Rasa | Ein Serverprogramm verwaltet viele Karten. Gruppen und Missionen bekommen eigene Kopien. Öffentliche Karten konnten mehrfach laufen | Die Karte ist in Felder von 25,6 m geteilt. Jeder sieht nur die Felder um sich herum, mindestens 51 m weit. Gegner überlegen viermal pro Sekunde. Zwei Gebiete haben im Nachbau je rund 200 bis 450 Gegner in 75 bis 79 Gruppen | [Nachbau durch Fans](https://github.com/InfiniteRasa/Rasa.NET), nicht der echte Server. Zum Original hat niemand eine technische Beschreibung gefunden |
| WoW | Ein Kontinent ist eine durchgehende Karte, bei Andrang mit Kopien. Im Test hielt ein Gebiet [rund 1.500 Spieler auf einem Haufen](https://news.blizzard.com/en-us/article/23504702/engineers-workshop-recreating-the-ahnqiraj-war-effort) | Rund 30.000 bis 35.000 je Kontinent, im Umkreis meist nur 10 bis 15. Gerechnet werden vor allem Gebiete mit Spielern in der Nähe. Der Server schickt Mobs als Weg ("lauf dorthin") und nicht jede Position einzeln | [AzerothCore](https://github.com/azerothcore/azerothcore-wotlk), ebenfalls ein Nachbau. Die Zahlen haben wir aus dessen Daten ausgezählt |
| Guild Wars 1 | Städte mit [höchstens 100 Spielern je Kopie](https://www.codeofhonor.com/blog/debugging-running-server-applications/), alles außerhalb nur für die eigene Gruppe. Hunderte Kopien je Server | Nur für die eigene Gruppe | Entwickler Patrick Wyatt |
| Guild Wars 2 | [Große Karten mit automatischen Kopien](https://wiki.guildwars2.com/wiki/Megaserver). Freunde, Gilde und Sprache bestimmen die Kopie | Keine Zahl gefunden | Wiki |
| New World | [2.500 Spieler je Welt](https://aws.amazon.com/blogs/gametech/the-unique-architecture-behind-amazon-games-seamless-mmo-new-world/), verteilt auf mehrere Server | Über 7.000 | Suchauszug aus dem Amazon-Blog |
| Dune: Awakening (Unreal) | [40 Spieler je Karte](https://duneawakening.com/news/server-structure-and-large-scale-multiplayer-mechanics-explained/), in der großen Wüste Hunderte über mehrere verbundene Karten | Keine Zahl gefunden | Funcom |
| PlanetSide 2 (Shooter) | [1.158 Spieler in einer Schlacht](https://www.planetside2.com/news/world-record-breaking-pts-event) | Kaum Mobs | Entwickler |

Was wir daraus übernehmen: Karte in Felder teilen, nur Nahes schicken, Mobs ohne Spieler in der Nähe schlafen lassen, Mobs als Wege schicken, Dungeons als eigene Kopien. Code übernehmen wir aus keinem dieser Projekte, das verbieten die Jam-Regeln.

### Engines

| Engine | Spiele |
| --- | --- |
| Eigene Engine | WoW, Guild Wars 1 und 2, Final Fantasy XIV, PlanetSide 2, [Tabula Rasa](https://www.gamedeveloper.com/business/gdc-designing-i-tabula-rasa-i-lessons-from-the-world-of-mmos) nach einem Neustart mit anfangs gekaufter Technik |
| Unreal | [Lost Ark](https://en.wikipedia.org/wiki/Lost_Ark_(video_game)), [Throne and Liberty](https://en.wikipedia.org/wiki/Throne_and_Liberty), [Dune: Awakening](https://en.wikipedia.org/wiki/Dune:_Awakening), [The First Descendant](https://en.wikipedia.org/wiki/The_First_Descendant) |
| Andere gekaufte Engine | [Helldivers 2](https://en.wikipedia.org/wiki/Helldivers_2) (Stingray), [Albion Online](https://en.wikipedia.org/wiki/Albion_Online) (Unity) |
| Godot | Kein großes MMO gefunden |

Bei WoW, Guild Wars, Final Fantasy XIV und PlanetSide 2 stützt sich die Angabe auf Wikis, Foren und Allgemeinwissen.

## Engine: Unreal 5.8

| | Unreal 5.8 | Eigene Engine | Godot 4.8 |
| --- | --- | --- | --- |
| Aussehen: Dschungel, Licht, Animation | Am besten, vieles fertig | Alles muss erst gebaut werden | Gut möglich, mit deutlich mehr Handarbeit. Kein realistischer Shooter als Beleg gefunden |
| Arbeit mit vielen Agents | Gebremst durch Binärdateien | Gut | Am besten |
| Risiko bis zum 28. Januar | Mittel | Sehr hoch | Mittel, aber beim Aussehen hoch |

**Eigene Engine: nein.** Allein an der Grafik von Tabula Rasa wurde [zwei Jahre gearbeitet](https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-19-deferred-shading-tabula-rasa). Ein Entwickler, der seine Engine komplett von KI-Agents schreiben ließ, brauchte [zehn Monate](https://medium.com/@eigenbom/building-a-game-engine-with-coding-agents-4707aa26039d). Jede Woche daran fehlt dem Spiel. Selbst bauen wir nur den Server, denn dort fehlt ein fertiges Produkt für unser Ziel.

**Was bei Unreal kostenlos ist:** Die Engine kostet nichts, erst ab [einer Million US-Dollar Umsatz](https://www.unrealengine.com/uses/games) werden 5 % auf den Teil darüber fällig. Die Serversoftware ist ebenfalls dabei. Auch Epics Online-Dienste für Anmeldung, Freunde und Gruppen kosten nichts. Den Rechner, auf dem der Server läuft, stellt Epic aber nicht. Nur für Spiele innerhalb von Fortnite betreibt Epic die Server, und die lassen sich nicht als eigenes ZIP abgeben.

**Eigener Server oder der von Unreal?** Der Server von Unreal nimmt uns viel Arbeit ab: Bewegung, Kollision, Laufwege und Vorausberechnung sind fertig. In einem [Test](https://bormor.dev/posts/iris-one-hundred-players/) mit 100 Spielern schaffte er auf 2 Kernen rund 65 Schritte pro Sekunde, von uns aus den veröffentlichten Messdaten nachgerechnet. Die dort genannten 15 bis 20 entstanden mit bremsenden Messwerkzeugen. Mobs und Kampf fehlten in dem Test. Für 300 Spieler und tausende Mobs auf einer Karte haben wir keinen Beleg gefunden. Die schnellere Technik dahinter nennt Epic [experimentell](https://dev.epicgames.com/documentation/en-us/unreal-engine/introduction-to-iris-in-unreal-engine).

Wegen der Vorgabe "möglichst viele auf einer Karte" ist der eigene Server unsere erste Wahl. Ein Gegentest mit derselben Szene entscheidet endgültig.

Nachteile von Unreal:

- Karten und Modelle sind Binärdateien. Jede hat immer nur einen Bearbeiter. Logik kommt in C++ und Datendateien.
- Windows-Versionen entstehen nur auf dem Windows-PC.
- Ein leeres Spiel belegte in Version 5.3 [234 MB](https://collava.app/c/renews/unreal-engine/how-to-reduce-package-size-for-unreal-engine-game-builds) von 512 MiB. Für 5.8 messen wir sofort.
- Kollision und Laufwege müssen aus Unreal an den Server übergeben werden.
- Große Mengen animierter Gegner haben in 5.8 laut einem [Fehlerbericht](https://forums.unrealengine.com/t/mass-crowds-using-skinnedmeshinstance-leak-gpu-memory-every-wave-of-spawned-and-killed-entities-permanently-grows-the-animation-track-pool-5-8/2742508) ein Speicherleck, wenn Gegner sterben und neu erscheinen. Nahe Figuren laufen deshalb ohne diese Technik. Ob Wiederverwenden hilft, zeigt der Test.
- Das [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016?lang=en) trägt den Hinweis "Allows usage with AI: No". Vor einer Nutzung muss das geklärt sein.

## Was alles auf der Karte ist

Ziel: eine durchgehende Karte, etwa 2 × 2 km, mit Siedlung, Außenposten und dem überwucherten Gebäude.

| Was | Menge zum Start | Wer rechnet | Was übers Netz geht |
| --- | --- | --- | --- |
| Spieler | 300, getestet bis 1.000 | Bewegung und Treffer beim Spieler, Server prüft | Nahe 10-mal pro Sekunde, ferne 1- bis 3-mal |
| Mobs | 3.000, getestet bis 10.000 | Server | Nur neue Wege, Ziel und Leben |
| Bosse | wenige | Server, feste Abläufe mit Zeitstempel | Start eines Angriffs, der PC zeigt ihn passend an |
| Feindliche Schüsse | viele | Server entscheidet, der PC zeigt sie | Nur der Abschuss, nicht jede Kugel |
| Beute | eigene je Spieler | Server | Nur an den Besitzer |
| Außenposten | 5 bis 10 | Server, Stand gilt für alle | Nur Änderungen |
| Persönlicher Quest-Stand | je Spieler | Server | Nur an den Spieler |
| Wachen, Lastwagen, Tiere, Schlachten in der Ferne | beliebig | Nur der PC, reine Dekoration | Nichts |
| Dungeons | 3 oder 6 Spieler | Eigene Kopie | Wie auf der Karte |

### So funktionieren die Mobs

1. **Gruppen:** Jede gehört zu einem Ort mit Anzahl, Umkreis und Zeit bis zur Rückkehr. Nie erscheint ein Mob im Blickfeld.
2. **Schlafen:** Ohne Spieler im Umkreis von 100 m tut ein Mob nichts und kostet fast nichts.
3. **Streifen:** Ab 100 m läuft er einfache Wege.
4. **Kämpfen:** Ab 45 m sucht er sich ein Ziel, prüft die Sicht, umgeht Hindernisse und hält Abstand zu anderen.
5. **Zielwahl:** Wer mehr Schaden macht oder als Tank reizt, zieht den Mob an. Er wechselt erst bei deutlichem Abstand, damit er nicht hin und her springt.
6. **Umkehren:** Zu weit weggelockt, läuft er heim, heilt sich und ist so lange unverwundbar. Steckt er fest, setzt ihn der Server zurück.
7. **Faire Menge:** Nur eine begrenzte Zahl greift denselben Spieler gleichzeitig an. Auch je Ort gibt es eine Obergrenze für kämpfende Mobs.
8. **Mehr Spieler, mehr Gegner:** Andrang bringt mehr und stärkere Gegner. Allein bleibt alles schaffbar.
9. **Angriffe:** Feindliche Schüsse sind langsam genug zum Ausweichen. Bosse kündigen Angriffe sichtbar an, haben Phasen und setzen sich zurück, wenn alle tot sind.
10. **Beute und Quests:** Jeder, der genug beiträgt, bekommt seinen eigenen Anteil.

**Treffer trotz Verzögerung:** Der PC zeigt Mobs etwa 100 ms verspätet und meldet bei jedem Treffer, welchen Zeitpunkt er gesehen hat. Der Server merkt sich die Mob-Positionen der letzten Sekunde und prüft Entfernung, Sicht, Feuerrate und Munition.

**Niemand wird von Unsichtbaren angegriffen:** Ein PC bekommt höchstens 120 Spieler und 120 Mobs. Immer dabei sind Bosse, die eigene Gruppe, das eigene Ziel und alles, was den Spieler angreift. Der Rest wird nach Entfernung aufgefüllt. Voll animiert sind nur die nächsten etwa 30 bis 40.

### Erster eigener Lasttest

Ein Wegwerfprogramm in C++ auf einem Prozessorkern mit 20 Schritten pro Sekunde, drei Läufe je Fall, schlechtester Wert. Ein Schritt darf höchstens 50 ms dauern.

| Spieler | Mobs | Lage | Mobs im Kampf | 99 % der Schritte unter | Datenmenge |
| --- | --- | --- | --- | --- | --- |
| 300 | 3.000 | verteilt | 670 | 1,5 ms | 6 Mbit/s |
| 300 | 10.000 | verteilt | 2.152 | 3,7 ms | 11 Mbit/s |
| 300 | 3.000 | Spieler auf einem Haufen, ein Drittel der Mobs dabei | 1.008 | 5,2 ms | 28 Mbit/s |
| 300 | 3.000 | Spieler und alle Mobs auf einem Haufen | 3.000 | 11,8 ms | 28 Mbit/s |
| 1.000 | 10.000 | verteilt | 6.081 | 7,9 ms | 39 Mbit/s |
| 1.000 | 5.000 | Spieler auf einem Haufen, 2.000 Mobs dabei | 2.038 | 27,5 ms | 94 Mbit/s |
| 1.000 | 5.000 | Spieler und alle Mobs auf einem Haufen | 5.000 | 51,4 ms | 94 Mbit/s |

**Das ist eine Untergrenze und kein Beweis.** Die Karte ist flach, gefundene Wege werden nicht benutzt, die Pakete enthalten Fülldaten. Es fehlen feindliche Schüsse, Fähigkeiten, Beute, Speichern, Verschlüsselung und eingehende Pakete. Zwei Council-Mitglieder schätzen, dass das echte Spiel 3- bis 15-mal so viel Rechenzeit braucht.

Was daraus folgt:

- Verteilt über die Karte sind 300 Spieler mit tausenden Mobs plausibel.
- Im Gedränge reicht ein Kern dann womöglich nicht. Deshalb laufen Auswahl und Versand der Daten auf mehreren Kernen, und die Zahl kämpfender Mobs je Ort ist begrenzt.
- 1.000 Spieler auf einem Haufen sind ein Versuch und kein Versprechen.

## Aufbau des Servers

| Teil | Aufgabe |
| --- | --- |
| Weltserver (Rust) | Karte, Mobs, Kampf, Beute, Außenposten. Spielregeln laufen auf einem Kern, der Versand auf mehreren |
| Dungeon-Server | Dasselbe Programm, je Gruppe eine eigene kleine Karte |
| Datenbank | Figuren, Ausrüstung, Quests. Speichern alle 60 Sekunden und bei wichtigen Ereignissen sofort |
| Zugang | Anmeldung ohne Konto über einen Schlüssel auf dem PC, Warteschlange, Sperren |
| Betrieb | Anzeige der Auslastung, tägliche Sicherung, Neustart nach Absturz |

### Verbindung zwischen Unreal und Server

| Schwierigkeit | Lösung |
| --- | --- |
| Gleiche Wände und Wege, auch Treppen und Stockwerke | Ein Befehl exportiert Kollision und Laufwege aus derselben Unreal-Karte. Der Bau bricht ab, wenn ein Quest-Ort nicht erreichbar ist |
| Gleiche Sprache auf beiden Seiten | Eine gemeinsame Rust-Bibliothek für Verbindung und Datenformat. Spiel und Bots benutzen sie |
| Gleiche Werte für Waffen, Mobs und Quests | Gemeinsame Textdateien |
| Lyra rechnet mit Unreals eigenem Server | Nur Waffengefühl und Animation übernehmen, nicht den Mehrspieler-Teil |
| Spiel ohne Internet | Der Server startet mit dem Spiel, ist nur auf dem eigenen PC erreichbar und endet mit ihm. Alle nötigen Windows-Dateien liegen im ZIP |

### Was für die Veröffentlichung dazugehört

- Die erste Questreihe hat Anfang und Ende und ist allein schaffbar, mindestens [15 Minuten lang](https://joinaigamejam.com/#/rules).
- Dungeons sind freiwillig oder passen sich einem einzelnen Spieler an.
- Außenposten gehören allen. Der Quest-Fortschritt zählt trotzdem für jeden einzeln, damit niemand warten muss.
- Mehrere Startpunkte, damit sich nicht alle an einer Stelle drängen.
- Kurznachrichten, Emotes und erzeugte Namen statt freiem Chat, weil das Spiel in Streams gezeigt wird. Dazu eine Möglichkeit, Störer zu entfernen.
- Nach der Abgabe darf sich das ZIP nicht mehr ändern. Schwierigkeit und Mengen liegen deshalb auf dem Server.

### Wenn der Server ausfällt oder niemand online ist

- **Niemand online:** Alle Pflichtaufgaben sind allein schaffbar.
- **Server aus:** Derselbe Server liegt im ZIP. Das Spiel startet ihn auf dem eigenen PC, nur für diesen Spieler und ohne Internet. So können auch die Organisatoren alles prüfen.
- **Ausfall mitten im Spiel:** Das Spiel versucht 30 Sekunden lang, sich neu zu verbinden, und bietet dann Offline an.
- Offline-Figur und Online-Figur sind getrennt, sonst könnte jeder seine Online-Figur fälschen.

### Hosting

Der User ist mit etwa 30 € im Monat für ein bis zwei Monate einverstanden.

| Ort | Kosten im Monat | Urteil |
| --- | --- | --- |
| Eigener Server zu Hause | 0 € | Für Entwicklung und Bot-Tests. Nicht öffentlich: Die Leitung reicht nicht für 300 Spieler im Gedränge, und ein Angriff träfe das private Netz |
| [OVH VPS-4](https://www.ovhcloud.com/de/vps/) | ab 23,75 € mit MwSt., monatlich kündbar laut Council etwa 28 € | Erste Wahl: 8 geteilte Kerne, 3 Gbit/s, Daten ohne Limit, Schutz vor Angriffen |
| [netcup RS 2000](https://www.netcup.com/en/server/root-server/rs-2000-g12.5-iv-24m-eu) | 46,81 € bei einem Monat Laufzeit | Falls der Lasttest eigene Kerne verlangt |
| [Oracle Always Free](https://docs.oracle.com/en-us/iaas/Content/FreeTier/freetier_topic-Always_Free_Resources.htm) | 0 € | 2 Kerne, oft nicht verfügbar. Höchstens als Reserve |
| [Railway](https://docs.railway.com/reference/pricing/plans) | Nur für Daten etwa 440 bis 610 € bei dauerhaft 300 Spielern | Nein, [kein UDP von außen](https://station.railway.com/feedback/udp-inboud-connections-9f036ffc) |

## Ausführlicher Engine-Vergleich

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

## 3D-Modelle und Animationen

1. Bild oder Concept Art wird mit einem Generator zum 3D-Modell.
2. Blender bereinigt das Modell, verkleinert es und prüft das Skelett.
3. Unreal importiert das Modell. Animationen werden dort auf das gemeinsame Skelett übertragen.

Zu beachten:

- **Hunyuan3D 2.1 nicht verwenden.** Die [Lizenz](https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1/blob/main/LICENSE) schließt EU, Großbritannien und Südkorea aus.
- Meshy kostet laut [Drittquelle](https://martinolszanecki-dot.github.io/ai3dtracker/tools/meshy/) 20 US-Dollar im Monat und liefert Skelett und Animationen mit. Preis und Rechte müssen vor einem Kauf beim Anbieter geprüft werden.
- Die [Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) ist frei (CC0). Belegt sind nur Pistolen-Animationen. Gute Gewehr-Animationen sind eine offene Lücke.

## Größte Risiken

1. **Umfang.** Ein MMO hat sehr viele Teile. Zuerst muss die erste Questreihe allein komplett spielbar sein, alles Weitere kommt danach.
2. **Übergang zwischen Unreal und eigenem Server.** Laufen Kollision oder Laufwege auseinander, stehen Mobs in Wänden.
3. **Grafik im Gedränge.** Viele animierte Figuren im Dschungel bremsen vermutlich vor dem Server.
4. **Tempo.** Nur ein Rechner baut die Windows-Version, und Binärdateien bremsen die Agents.
5. **Platz im ZIP.** Alles zusammen muss unter 512 MiB bleiben.

## Erster Test nach der Entscheidung

**Schritt 1:** Ein leeres Unreal-Spiel als ZIP. Es muss unter 250 MB bleiben.

**Schritt 2:** Eine Dschungellichtung mit Treppe und zweitem Stockwerk, einer Waffe, zwei Mob-Arten und einem angekündigten Boss-Angriff, verbunden mit dem eigenen Server. Dazu 300, dann 1.000 Bots und 3.000 Mobs, erst verteilt, dann alle auf einem Haufen. Bestanden ist er bei 300 Bots, wenn alles zugleich gilt:

- Mindestens 60 Bilder pro Sekunde in 1080p auf dem Windows-PC, auch im Gedränge und nach vielen Gegnerwellen.
- 99 % der Serverschritte dauern weniger als 50 ms, bei höchstens 150 kbit/s je Spieler und mit wirklich angekommenen Paketen.
- Mobs laufen sauber über die Treppe, kehren um und stecken nicht in Wänden.
- Aussehen und Schussgefühl überzeugen den User, auch mit 100 ms Verzögerung und verlorenen Paketen.
- Mit abgeschaltetem Server und ohne Internet läuft alles allein weiter.

**Schritt 3:** Dieselbe Szene mit dem Server von Unreal als Gegentest. Schafft er 300 Spieler mit Mobs, nehmen wir ihn, weil er viel Arbeit spart.

**Stichtag 7. Januar:** Dann stehen Engine und Server fest. Scheitert der eigene Server, nehmen wir den von Unreal mit weniger Spielern je Kopie. Scheitert Unreal an Bildrate, Größe oder Bauen, wechseln wir zu Godot.

Dafür nötig: Freigabe für Unreal 5.8 und Visual Studio auf dem Windows-PC. Für Schritt 3 zusätzlich der Quellcode von Unreal, dafür muss ein GitHub-Konto mit Epic verknüpft sein.

## Offen

- Standort des Servers: Europa oder USA. Davon hängt die Verzögerung für die meisten Spieler ab.
- Wie lange der Server nach dem Jam laufen soll.
- Mindestanforderungen an den PC stehen erst nach dem Test fest.
- Generator für die 3D-Modelle und Quelle für Gewehr-Animationen.
