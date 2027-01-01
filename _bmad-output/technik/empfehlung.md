# Technik: Vergleich und Empfehlung

Stand 2027-01-01. Status: **Vorschlag, der User hat noch nicht entschieden.**

Kennzeichnung: "Belegt" steht in der verlinkten Quelle. "Einschätzung" ist unser Schluss daraus. Im Projekt gemessen wurde bisher nichts.

## Empfehlung

| Frage | Vorschlag |
| --- | --- |
| Engine | Godot 4.8 |
| Zielplattform | Windows-Programm als ZIP auf itch.io |
| Mehrspieler | Kleine Gruppen. Ein Spieler ist Gastgeber, die Vermittlung läuft über Epic Online Services. Ohne Verbindung läuft dasselbe Spiel allein weiter |
| Hosting | Kein eigener Spielserver |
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

### Vorschlag

- Jede Gruppe spielt beim Gastgeber. Mehr Spieler bedeuten mehr Gruppen und keine zusätzliche Last auf einem Server von uns.
- Das Spiel läuft immer lokal. Mitspieler kommen nur dazu. Fällt die Vermittlung aus, spielt man allein weiter.
- Startwert zum Testen: 4 Spieler je Gruppe. Die Grenze von Epic liegt bei [64 je Lobby](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobby-interface/lobby-interface-reference).

### Kosten

| Weg | Kosten | Verhalten bei Andrang |
| --- | --- | --- |
| Epic Online Services, Spieler als Gastgeber | 0 € laut [Kostenvergleich](https://accelbyte.io/blog/best-game-backend-for-real-time-multiplayer-matchmaking) | Wächst mit den Spielern |
| Eigener Mietserver | Ab 5,99 € im Monat ohne MwSt. mit 20 TB Datenmenge ([Hetzner](https://www.hetzner.com/cloud/cost-optimized/)). Beim Abruf waren alle Tarife dieser Reihe als nicht verfügbar markiert | Wir müssen selbst nachlegen |
| Spawn | 0 € | Spawn kümmert sich darum |

Epic hostet kostenlos keine Spielserver, auch nicht für Unreal-Spiele. Kostenlos sind Vermittlung, Lobbys und die Weiterleitung zwischen Spielern. Das geht auch mit Godot, über die [Erweiterung EOSG](https://github.com/3ddelano/epic-online-services-godot) (MIT-Lizenz, Version 3.1.0 vom 2026-12-17).

### Nachteile

- Geht der Gastgeber, endet die gemeinsame Runde. Jeder muss dann allein oder in einer neuen Gruppe weiterspielen können.
- Der Gastgeber könnte schummeln. Für ein Spiel gegen Monster ist das vertretbar.
- Mitspieler können unter Umständen die IP-Adresse des anderen sehen. Die Weiterleitung über Epic lässt sich erzwingen.
- Nötig ist ein kostenloses Entwicklerkonto bei Epic. Spieler brauchen laut [Entwicklerbericht](https://github.com/bg9m9r/majik.client/issues/104) kein Konto.
- Die Zugangskennung des Spiels darf nicht ins öffentliche Repo.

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

Dafür nötig: Freigabe für Godot 4.8 samt Exportvorlagen auf einem Linux-Rechner und für das Starten der Testversion auf dem Windows-PC.

## Offen

- Bei den Organisatoren nachfragen, ob die Vermittlung über Epic ohne Spielerkonto als Anmeldung bei einem Drittanbieter gilt. Die Regeln verlangen vorher eine Anfrage in `#submission-support`.
- Mindestanforderungen an den PC stehen erst nach dem Test fest.
- Generator für die 3D-Modelle und Quelle für Gewehr-Animationen.
