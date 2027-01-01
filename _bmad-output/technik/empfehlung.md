# Technik: Vergleich und Empfehlung

Stand 2027-01-01. Status: **Der User hat ein MMO mit Server und Client vorgegeben und die Installation von Unreal für die Testszene freigegeben. Ob Unreal endgültig bleibt, zeigt diese Testszene.**

Kennzeichnung: "Belegt" steht in der verlinkten Quelle. "Einschätzung" ist unser Schluss daraus. Im Spiel gemessen wurde bisher nichts.

## Empfehlung

| Frage | Vorschlag |
| --- | --- |
| Engine | Unreal Engine 5.9, Gründe im [Projektaufbau](projektaufbau.md#version-der-engine). Keine eigene Engine |
| Zielplattform | Windows-Programm als ZIP auf itch.io |
| Mehrspieler | Offene Karte mit erstem Ziel 100 Spieler je Kopie, danach so viele wie messbar möglich. Bei mehr Andrang öffnen weitere Kopien. Dungeon für genau 6, allein mit fünf KI-Begleitern |
| Server | Der mitgelieferte Server von Unreal. Teile, die im Test bremsen, ersetzen wir durch eigene |
| Hosting | Entwicklung zu Hause, zur Veröffentlichung ein Mietserver für etwa 24 bis 47 € im Monat |
| Bauen | Spiel und Server auf dem Windows-PC |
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

### Was 2025 und 2026 erschienen ist

| Spiel | Erschienen | Engine |
| --- | --- | --- |
| [Aion 2](https://en.wikipedia.org/wiki/Aion_2_(video_game)) | November 2025 in Korea, Oktober 2026 weltweit | Unreal 5 |
| [Dune: Awakening](https://en.wikipedia.org/wiki/Dune:_Awakening) | Juni 2025 | Unreal 5 |
| [ArcheAge Chronicles](https://wccftech.com/ue5-action-mmorpgs-archeage-chronicles-and-chrono-odyssey-dated-for-q4-2025-and-fy-2026-respectively/) | November 2026, früher Zugang | Unreal 5 |
| [Ashes of Creation](https://en.wikipedia.org/wiki/Ashes_of_Creation) | Dezember 2025, früher Zugang, inzwischen eingestellt | Unreal 5 |
| [Pax Dei](https://playpaxdei.com/en-us/faq/tech) | 2025 | Unreal |
| [Where Winds Meet](https://en.wikipedia.org/wiki/Where_Winds_Meet) | November 2025 | Messiah, eigene Engine von NetEase |
| [Destiny: Rising](https://en.wikipedia.org/wiki/Destiny:_Rising), Shooter fürs Handy | August 2025 | Messiah |
| BitCraft Online | Juni 2025, früher Zugang | Unity |

Eine [Datenbank für Online-Spiele](https://www.mmochronicles.com/en/game-engines) zählt für 2025 bis 2027 42 Titel mit bekannter Engine: 20 mit Unreal, 11 mit Unity, 8 mit eigener Engine, 3 mit anderen. Godot taucht dort nicht auf. Die Liste enthält auch Online-Shooter und noch nicht erschienene Spiele.

Spieler je Kartenkopie, beides nur aus Fan-Quellen: ArcheAge Chronicles [etwa 100](https://archeagechronicles-guide.wiki/channels-and-servers/), Aion 2 im großen Kampfgebiet [1.100 bis 1.500](https://aion2.wiki.fextralife.com/Abyss). Welchen Server Aion 2 benutzt, haben wir nicht herausgefunden.

## Engine: Unreal

Verglichen wurde Version 5.8. Gebaut wird mit 5.9, weil deren Quellcode ohne Kontoverknüpfung öffentlich ist.

| | Unreal 5.8 | Eigene Engine | Godot 4.8 |
| --- | --- | --- | --- |
| Aussehen: Dschungel, Licht, Animation | Am besten, vieles fertig | Alles muss erst gebaut werden | Gut möglich, mit deutlich mehr Handarbeit. Kein realistischer Shooter als Beleg gefunden |
| Arbeit mit vielen Agents | Gebremst durch Binärdateien | Gut | Am besten |
| Risiko bis zum 28. Januar | Mittel | Sehr hoch | Mittel, aber beim Aussehen hoch |

**Eigene Engine: nein.** Allein an der Grafik von Tabula Rasa wurde [zwei Jahre gearbeitet](https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-19-deferred-shading-tabula-rasa). Ein Entwickler, der seine Engine komplett von KI-Agents schreiben ließ, brauchte [zehn Monate](https://medium.com/@eigenbom/building-a-game-engine-with-coding-agents-4707aa26039d). Jede Woche daran fehlt dem Spiel.

**Was bei Unreal kostenlos ist:** Die Engine kostet nichts, erst ab [einer Million US-Dollar Umsatz](https://www.unrealengine.com/uses/games) werden 5 % auf den Teil darüber fällig. Die Serversoftware ist ebenfalls dabei. Auch Epics Online-Dienste für Anmeldung, Freunde und Gruppen kosten nichts. Den Rechner, auf dem der Server läuft, stellt Epic aber nicht. Nur für Spiele innerhalb von Fortnite betreibt Epic die Server, und die lassen sich nicht als eigenes ZIP abgeben.

**Warum der Server von Unreal:** Spiel und Server entstehen aus demselben Projekt. Sie kennen dieselben Wände, Laufwege, Waffen und Mobs. Damit haben wir früh etwas Spielbares und können messen. Der Aufwand eines eigenen Servers ist kein Gegenargument mehr, denn den übernehmen KI-Agents.

**Wenn 100 zu wenig sind:** Der Test zeigt, was zuerst bremst. Genau diesen Teil ersetzen wir dann durch eigene Technik, zum Beispiel die Mobs oder das Verteilen der Daten. Das Spiel bleibt dabei in Unreal. So nähern wir uns den großen Zahlen schrittweise.

Was andere damit erreichen:

| Beispiel | Spieler je Karte oder Gebiet |
| --- | --- |
| [Pax Dei](https://playpaxdei.com/en-us/faq/tech), MMO mit dem Server von Unreal | etwa 150, darüber weitere Kopien |
| [Dune: Awakening](https://duneawakening.com/news/server-structure-and-large-scale-multiplayer-mechanics-explained/) | 40 auf der Heimatkarte |
| [Fortnite](https://dev.epicgames.com/documentation/en-us/unreal-engine/introduction-to-iris-in-unreal-engine) | 100 |
| [Lasttest eines Entwicklers](https://bormor.dev/posts/iris-one-hundred-players/) mit 100 Spielern ohne Mobs und Kampf | rund 65 Schritte pro Sekunde auf 2 Kernen, von uns aus den veröffentlichten Daten nachgerechnet |

Meinungen aus den Communitys: In den Unreal-Foren rät ein Entwickler ausdrücklich zu [Unreals Server](https://forums.unrealengine.com/t/is-it-the-best-way-to-create-mmorpg-game-using-an-unreal-engine-with-a-custom-server-in-c/577588). Ältere Beiträge rechnen meist mit [64 bis 128 Spielern je Karte](https://forums.unrealengine.com/t/rpg-mmo-server-system-for-ue4/80197). Reddit und die YouTube-Videos selbst konnten wir nicht öffnen, nur Suchauszüge und Begleittexte.

Mehr als etwa 150 auf einer Karte schaffen Studios mit eigener Technik, zum Beispiel [Mortal Online 2](https://starvault.se/technology/) nach eigenen Angaben rund 500 in einer Schlacht. Unreal 5.9 kann mehrere Server zu einer Welt verbinden. Das ist experimentell, und ein [Versuch](https://forums.unrealengine.com/t/one-seamless-world-on-4-servers-with-moving-borders-ue-5-9-multiserver-replication-iris-what-worked-and-what-we-ran-into/2887761) kam damit nur auf etwa 112 Spieler.

Nachteile von Unreal:

- Karten und Modelle sind Binärdateien. Jede hat immer nur einen Bearbeiter. Logik kommt in C++ und Datendateien.
- Windows-Versionen entstehen nur auf dem Windows-PC.
- Ein leeres Spiel belegte in Version 5.3 [234 MB](https://collava.app/c/renews/unreal-engine/how-to-reduce-package-size-for-unreal-engine-game-builds) von 512 MiB. Für 5.8 messen wir sofort.
- Für die Serverversion muss Unreal aus dem Quellcode gebaut werden. Das belegt mehrere hundert GB auf dem Bau-Rechner.
- Die neue Netzwerktechnik von Unreal (Iris) stürzte bei einem Entwickler mit [128 Verbindungen](https://forums.unrealengine.com/t/unreal-engine-server-crash-at-128-players-how-to-raise-iris-connection-limit/2660162) ab. Für mehr als etwa 120 Spieler muss das geklärt sein.
- Große Mengen animierter Gegner haben in 5.8 laut einem [Fehlerbericht](https://forums.unrealengine.com/t/mass-crowds-using-skinnedmeshinstance-leak-gpu-memory-every-wave-of-spawned-and-killed-entities-permanently-grows-the-animation-track-pool-5-8/2742508) ein Speicherleck, wenn Gegner sterben und neu erscheinen. Nahe Figuren laufen deshalb ohne diese Technik. Ob Wiederverwenden hilft, zeigt der Test.
- Das [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016?lang=en) trägt den Hinweis "Allows usage with AI: No". Vor einer Nutzung muss das geklärt sein.

## Was alles auf der Karte ist

Ziel: eine durchgehende Karte, etwa 1,5 × 1,5 km, mit dem Outpost in der Mitte, Straße, Sumpf, Lager und dem Nest darunter.

| Was | Menge zum Start | Wer rechnet | Was übers Netz geht |
| --- | --- | --- | --- |
| Spieler | 100 je Kopie, getestet bis 150 | Eigener PC zeigt Bewegung und Schüsse sofort, der Server prüft | Nahes oft, Fernes selten |
| Mobs | etwa 1.000 auf der Karte, davon 200 bis 300 gleichzeitig wach | Server | Nahes oft, Fernes selten |
| Bosse | wenige | Server, feste Abläufe mit Zeitstempel | Start eines Angriffs, der PC zeigt ihn passend an |
| Feindliche Schüsse | viele | Server entscheidet, der PC zeigt sie | Nur der Abschuss, nicht jede Kugel |
| Beute | eigene je Spieler | Server | Nur an den Besitzer |
| Outpost | Drei Phasen, dazu der eigene optische Ausbau je Spieler | Phase auf dem Server, Optik auf dem PC | Nur Änderungen |
| Persönlicher Quest-Stand | je Spieler | Server | Nur an den Spieler |
| Wachen, Lastwagen, Tiere, Schlachten in der Ferne | beliebig | Nur der PC, reine Dekoration | Nichts |
| Nest (Dungeon) | 6 Spieler, freie Plätze füllen KI-Begleiter | Server, je Gruppe getrennt | Wie auf der Karte |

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

**Treffer trotz Verzögerung:** Der eigene PC zeigt den Treffer sofort und meldet ihn dem Server. Der prüft Entfernung, Sicht, Feuerrate und Munition mit etwas Spielraum.

**Niemand wird von Unsichtbaren angegriffen:** Bosse, die eigene Gruppe, das eigene Ziel und alles, was den Spieler angreift, werden immer übertragen. Voll animiert sind nur die nächsten etwa 30 bis 40 Figuren.

**Zur Menge:** In einem [Versuch mit Unreal 5.9](https://forums.unrealengine.com/t/one-seamless-world-on-4-servers-with-moving-borders-ue-5-9-multiserver-replication-iris-what-worked-and-what-we-ran-into/2887761) brauchten 727 Mobs, die nur herumliefen, 24 von 33 ms. Kämpfende Mobs kosten mehr. Deshalb schlafen die meisten, und wache Mobs benutzen eine sparsame Figur statt der vollen Spielerfigur.

## Aufbau des Servers

| Teil | Womit |
| --- | --- |
| Welt und Dungeons | Server von Unreal, ein Programm je Kartenkopie |
| Speichern von Figuren, Starten von Kopien | [Open World Server](https://github.com/Dartanlla/OWS), kostenlos (MIT), für Unreal 5 gemacht, zuletzt im Dezember 2026 geändert. Ein großes veröffentlichtes Spiel damit haben wir nicht gefunden. Passt es nicht, reicht ein kleines eigenes Programm mit Datenbank |
| Anmeldung | Ohne Konto. Das Spiel legt beim ersten Start selbst einen Schlüssel an, und der Spieler klickt nur auf "Spielen" |
| Betrieb | Anzeige der Auslastung, tägliche Sicherung, Neustart nach Absturz, Störer entfernen |

### Was für die Veröffentlichung dazugehört

- Die erste Questreihe hat Anfang und Ende und ist allein schaffbar, mindestens [15 Minuten lang](https://joinaigamejam.com/#/rules).
- Das Nest ist allein mit fünf KI-Begleitern schaffbar.
- Der Outpost hat drei Phasen. In einer Gruppe gilt die des Gruppenleiters.
- Gruppen und Freunde landen in derselben Kopie.
- Kurznachrichten, Emotes und erzeugte Namen statt freiem Chat, weil das Spiel in Streams gezeigt wird.
- Nach der Abgabe darf sich das ZIP nicht mehr ändern. Schwierigkeit und Mengen lassen sich deshalb auf dem Server einstellen.

### Wenn der Server ausfällt oder niemand online ist

- **Niemand online:** Alle Pflichtaufgaben sind allein schaffbar.
- **Server aus:** Unreal kann dasselbe Spiel ohne Server auf dem eigenen PC ausführen, nur für diesen Spieler und ohne Internet. So können auch die Organisatoren alles prüfen.
- **Ausfall mitten im Spiel:** Das Spiel versucht 30 Sekunden lang, sich neu zu verbinden, und bietet dann Offline an.
- Offline-Figur und Online-Figur sind getrennt, sonst könnte jeder seine Online-Figur fälschen.

### Hosting

Der User ist mit etwa 30 € im Monat für ein bis zwei Monate einverstanden.

| Ort | Kosten im Monat | Urteil |
| --- | --- | --- |
| Eigener Server zu Hause | 0 € | Für Entwicklung und Bot-Tests. Nicht öffentlich: Die Leitung ist knapp, und ein Angriff träfe das private Netz |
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

## Passt das Spieldesign dazu?

Geprüft am 2027-01-01 gegen die Anforderungen aus dem Spieldesign. **Ja, Unreal mit seinem Server trägt alles davon.** Open World Server hilft nur beim Speichern und beim Starten von Kartenkopien. Die große Karte zerteilen wir damit nicht, denn der Wechsel zwischen seinen Servern ist [nicht nahtlos](https://github.com/Dartanlla/OWS/blob/main/docs/faq.md).

| Anforderung | Weg | Schwierigkeit |
| --- | --- | --- |
| Große Karte ohne Ladepausen | [World Partition](https://dev.epicgames.com/documentation/unreal-engine/world-partition-in-unreal-engine) lädt beim Spieler nur die Umgebung. Der Server behält die ganze Region im Speicher. Weitere Regionen kommen später in dieselbe Karte | Mittel |
| Phasen am Outpost, Phase des Gruppenleiters | Der Server schickt jedem nur die Figuren seiner Phase. Dafür gibt es ein freies [Zusatzpaket für 5.8](https://github.com/Paratus/ActorPhasing_UE5) (MIT). Es ist neu und kaum verbreitet, also erst testen | Mittel |
| Nest je Gruppe getrennt und nahtlos | Siehe unten | **Hoch** |
| Fünf KI-Begleiter | Laufen auf dem Server. Jeder Bodenangriff meldet ihnen Fläche und Zeitpunkt, sie müssen nichts "sehen" | **Hoch** |
| Boss mit drei Phasen und zwölf Angriffen, faires Ausweichen | Siehe unten | **Hoch** |
| 100 Gegnerarten über Daten | 20 Grundkörper als Vorlage, 5 Formen je Körper als Datensatz mit Größe, Zusatzteilen, Werten und Wirkung | Gering, aber Platzfrage |
| Abschüsse je Waffe | Jede Waffe hat eine feste Nummer. Der Server zählt und speichert gesammelt, im Offline-Spiel auf dem PC | Gering |
| Truck begleiten | Fährt auf dem Server eine feste Strecke, gehört zur Phase der Gruppe | Gering |

### Die drei schwierigsten Punkte

**1. Das Nest, für jede Gruppe getrennt und ohne Ladepause.**

- **Weg:** Das Nest liegt fest unter dem Gebäude in derselben Karte. Jede Gruppe bekommt dort ihre eigene Phase mit eigenen Gegnern. Man läuft einfach hinunter.
- **Problem:** Jede Gruppe kostet eigene Gegner und Begleiter. Bei geschätzt 25 KI-Figuren je Gruppe sind acht Gruppen schon 200. Gehen viele allein hinein, wird das der größte Brocken für den Server.
- **Einfacher:** Eine Obergrenze für gleichzeitige Gruppen auf der Karte. Alle weiteren kommen auf einen eigenen Server. Der Wechsel dorthin braucht kurz Ladezeit, die ein Abstieg hinter einer Schleuse verdeckt.

**2. Faires Ausweichen trotz Verzögerung.**

- **Weg:** Der Server kündigt jeden Angriff mit Fläche und genauem Einschlagzeitpunkt an. Alle sehen die Warnung passend zu dieser Zeit. Ob man getroffen wurde, entscheidet der eigene PC. Der Server prüft nur, ob das plausibel ist.
- **Folge:** Was auf dem eigenen Bildschirm ausgewichen ist, trifft nicht. Schummeln wird etwas leichter, das ist ohne Kampf gegen Spieler vertretbar.
- **Einfacher:** Warnzeiten von mindestens einer Sekunde und wenige Grundformen: Kreis, Kegel, Linie, Ring. Zwölf Angriffe entstehen dann aus Daten und nicht aus zwölf Sonderlösungen.

**3. Phasen, wenn sich Wände unterscheiden.**

- **Problem:** Die Laufwege der Figuren gelten für alle Phasen gemeinsam. Steht eine Mauer nur in einer Phase, laufen Figuren dagegen oder hindurch.
- **Einfacher:** In Phasen stecken nur Figuren, Trucks und Dinge ohne Hindernis. Neue Gebäude stehen dort, wo vorher Schutt lag. Das sieht das Spieldesign schon so vor. Die Phase wechselt nur außerhalb des Kampfes.

### Start ohne Installation und ohne Anmeldung

- Unreal kann die nötigen Windows-Dateien [neben das Spiel legen](https://dev.epicgames.com/documentation/unreal-engine/project-section-of-the-unreal-engine-project-settings), statt einen Installer mitzuliefern. Einstellung: "Include Prerequisites Installer" aus, "Include App-Local Prerequisites" an.
- In Version 5.7 fehlten diese Dateien [bei einem bestimmten Bauweg](https://forums.unrealengine.com/t/unreal-5-7-not-including-prerequisites/2704561). Deshalb testen wir jedes ZIP auf einem frischen Windows ohne Zusatzprogramme und ohne Internet.
- Auf den Server kommt man ohne Konto und ohne Eingabe. Ist er nicht erreichbar, startet dasselbe Spiel offline.

### Passt alles ins ZIP?

**Ja, aber nur mit festen Obergrenzen je Bereich.** Eng sind die 512 MiB gepackt. Die 2 GiB entpackt sind unkritisch, weil Unreal seine Inhalte schon gepackt ablegt.

Der größte Brocken sind Oberflächenbilder. Nach [Zahlen von Epic](https://dev.epicgames.com/documentation/unreal-engine/nanite-technical-details) belegen Farbe und Struktur in 4K zusammen 30 MB, ein Modell mit 1,5 Millionen Dreiecken 20 MB. Daraus geschätzt kostet ein Satz aus Farbe, Struktur und Glanz in 2K rund 9,5 MB und in 1K rund 2,4 MB.

| Bereich | Obergrenze |
| --- | --- |
| Engine und Programm | 150 MB |
| Welt: Gelände, Pflanzen, Gebäude | 120 MB |
| 100 Gegner | 75 MB |
| Boss und vier Minibosse | 20 MB |
| Spieler, Waffen, Begleiter | 35 MB |
| Sprache, Musik, Geräusche | 40 MB |
| Oberfläche und Effekte | 10 MB |
| **Summe** | **450 MB**, dazu rund 85 MB Reserve |

Die Obergrenzen sind unsere Planung und keine Messwerte. Daraus folgt:

- **Eigene Bilder für jede der 100 Gegnerarten gehen nicht.** In 2K wären das 950 MB, in 1K noch 240 MB. Jede der fünf Familien teilt sich einen Bildersatz. Die Formen unterscheiden sich durch Größe, Farbe, Zusatzteile und Leuchten. Ähnliche Körper teilen sich Skelett und Animationen.
- **Die Welt entsteht aus einem Baukasten:** etwa 6 große und 12 kleine Bildersätze, immer wieder neu kombiniert. 4K gibt es höchstens für den Boss.
- **Das Programm selbst muss schrumpfen.** Ein leeres Spiel lag in Version 5.3 bei 234 MB. Ohne Installer und unnötige Zusatzpakete sind laut [Anleitung](https://collava.app/c/renews/unreal-engine/how-to-reduce-package-size-for-unreal-engine-game-builds) bis zu 175 MB weniger möglich, vor dem Packen gerechnet.
- **Jeder Bau misst die Größe** und meldet, welcher Bereich über seiner Grenze liegt. Ab 480 MB gilt er als fehlgeschlagen.

### Inhalte während des Spiels nachladen

**Nicht im Jam-Beitrag.** Technisch ist es üblich, und Unreal kann es. Die [Jam-Regeln](https://joinaigamejam.com/#/rules) sprechen aber dagegen, geprüft am 2027-01-01:

- Gefordert ist ein eigenständiges ZIP als einziger Upload. Externe Downloads sind nicht zulässig.
- Versteckte Downloads sind verboten und können zum Ausschluss führen.
- Das Spiel muss ohne unseren Server vollständig prüfbar sein. Nachgeladene Gegner würden dann fehlen.

Ob ein offen angekündigter, freiwilliger Download erlaubt wäre, steht dort nicht ausdrücklich. Das könnten nur die Organisatoren beantworten. Der Plan kommt ohne aus.

**Nach dem Jam ja.** Wir teilen die Inhalte von Anfang an in Pakete nach Gebiet und Gegnerfamilie. Dann lassen sich später weitere Planeten und Gegner nachladen, ohne das Spiel umzubauen. Zahlenwerte wie Leben oder Menge der Gegner kommen auch im Jam-Beitrag vom Server.

## Größte Risiken

1. **Umfang.** Ein MMO hat sehr viele Teile. Zuerst muss die erste Questreihe allein komplett spielbar sein, alles Weitere kommt danach.
2. **Menge auf einer Karte.** 100 Spieler mit vielen kämpfenden Mobs sind ein Ziel und noch nicht gemessen. Gemini schätzt nur 40 bis 80.
3. **Grafik im Gedränge.** Viele animierte Figuren im Dschungel bremsen vermutlich vor dem Server.
4. **Tempo.** Nur ein Rechner baut die Windows-Version, und Binärdateien bremsen die Agents.
5. **Platz im ZIP.** Eine große Welt mit 100 Gegnerarten passt nur mit geteilten Bildern und festen Obergrenzen.
6. **Nest für viele Gruppen zugleich.** Jede Gruppe kostet den Server eigene Gegner und Begleiter.

## Erster Test nach der Entscheidung

**Schritt 1:** Ein leeres Unreal-Spiel als ZIP. Es muss unter 250 MB bleiben.

**Schritt 2:** Ein einfacher Raum mit Sturmgewehr, Dienstpistole und Läufern. Der User spielt ihn, bis sich das Schießen gut anfühlt. Erst dann geht es weiter.

**Schritt 3:** Echte Räume aus dem Spieldesign als graue Klötze: der Innenhof der unteren Ebene mit Galerie und Dickicht, dann Schleuse und Wurzelschacht als Weg ins Nest. Gänge sind mindestens 4 × 4 Meter groß. Darin:

- der Hirte mit zehn Läufern, neue Formen entstehen nur aus Daten
- Laufwege über Treppe und Galerie, auch für die Gegner
- ein Bodenangriff mit Ankündigung
- fünf KI-Begleiter, die mitlaufen und ausweichen
- zwei Phasen an derselben Stelle, mit einem Truck in nur einer davon
- 50, 100 und 150 Bots mit 200 bis 300 wachen Gegnern, erst verteilt, dann auf einem Haufen
- 1, 4 und 8 Gruppen gleichzeitig im Nest

Bestanden ist er bei 100 Bots, wenn alles zugleich gilt:

- Mindestens 60 Bilder pro Sekunde in 1080p auf dem Windows-PC, auch im Gedränge.
- Der Server hält 20 Schritte pro Sekunde, auch mit vier Gruppen im Nest.
- Der Gang ins Nest hat keine Ladepause und keinen Ruckler.
- Gruppen im Nest und Spieler in verschiedenen Phasen sehen und behindern sich nicht.
- Bei 150 ms Verzögerung trifft nichts, dem man sichtbar ausgewichen ist.
- Die Begleiter kommen ohne Hilfe durch den Raum und weichen aus.
- Aussehen und Schussgefühl überzeugen den User.
- Das ZIP startet auf einem frischen Windows ohne Installation, ohne Konto und ohne Internet.

Nicht im Test: Beute, Quests, Skilltree und weitere Bossangriffe. Sie sind Fleißarbeit und kein technisches Risiko.

Das Ergebnis bestimmt, wie viele Spieler eine Kopie aufnimmt. Danach erhöhen wir die Zahl, bis es nicht mehr geht, und ersetzen die Teile, die bremsen. **Stichtag ist der 7. Januar.**

Zwei Rechner reichen zum Start: der Windows-PC baut Spiel und Server, der Mac dient für Blender und die Arbeit an Karten. Ein Linux-Rechner mit Grafikkarte kommt dazu, wenn sich Bauten stauen oder die Bots eigene Leistung brauchen.

Ordner, Git LFS, automatischer Bau und Regeln für mehrere Agents stehen im [Projektaufbau](projektaufbau.md).

## Offen

- Standort des Servers: Europa oder USA. Davon hängt die Verzögerung für die meisten Spieler ab.
- Wie lange der Server nach dem Jam laufen soll.
- Mindestanforderungen an den PC stehen erst nach dem Test fest.
- Generator für die 3D-Modelle und Quelle für Gewehr-Animationen.
