# Phasen-Analyse: Gemischter Questfortschritt auf demselben Server (H1 neben H9)

**Stand:** Untersuchung auf Basis von `jam/fix-koop` (ohne Code-Änderung — Entscheidung folgt danach).  
**Fragestellung:** Was geschieht heute auf einem gemeinsamen Server, wenn gleichzeitig ein neuer Spieler in **H1 (Aufschlag)** und ein fertiger Spieler in **H9 (Meldung)** online sind?

---

## 1. Ausgangslage im Code

Heute betreibt der Server genau **eine** geteilte `UWorld` mit genau einem globalen Satz aus:

- `AOutpostGameState::CourtyardState` (`Ruine` / `Vorposten` / `Fertig`, in `OutpostScene.cpp`),
- `AOutpostGate` (ein globales `bOpen` je Tor-Actor, in `OutpostGate.cpp`),
- `AOutpostQuestState::LightState` (ein globales Licht-Preset `day` / `night` / `breach` / `outpost_finished`),
- `AOutpostQuestState::AppliedCoreEvents` und `AOutpostEvents` (einmalige Weltanimationen und K1-Schalter),
- `UOutpostNpcSubsystem` (eine NPC-Besetzung je Hofzustand; `SyncQuestPositionedNpcs` nutzt `IsQuestActiveForAnyPlayer`),
- `AOutpostEnemy` / `UOutpostBossComponent` / `FWaveRuntime` (ein gemeinsamer Gegner-, Boss- und Wellenbestand),
- `UOutpostTrafficSubsystem` (Versorgungs-LKW ab Zustand `Fertig`).

Durch die Nachbesserungen in `jam/fix-koop` (Punkte 2, 3, 6, 7) vergiftet ein H1-Spielstand die Welt beim Speichern nicht mehr, die H9-Horizontlichter gelten je Spieler, Unbeteiligte zählen nicht in die Große Welle, und ein neuer Spieler dreht laufende Nacht oder den Hof nicht mehr zurück. **Der eigentliche Weltenkonflikt bleibt aber bestehen**, weil der Server bei gleichzeitigem H1- und H9-Betrieb gezwungenermaßen den weiter fortgeschrittenen Weltzustand (`Fertig` + offene Tore) zeigt.

---

## 2. Was je Ort und Quest für den neuen Spieler kaputt oder verwirrend ist

### 2.1 Übersicht nach Orten

| Ort | Erwarteter Zustand für H1 | Tatsächlicher Zustand bei gleichzeitigem H9 | Folge für den neuen Spieler |
| --- | --- | --- | --- |
| **Landezone & Vorplatz** | `Ruine`, kaputte Kapsel, verlassener Vorplatz, geschlossene Sperre (`sperre_vorplatz`), Tageslicht (`day`), keine befreundeten Patrouillen | `Fertig` (`zustaende/fertig.json`), voll aufgebauter Vorposten, LKW fahren (`OutpostTraffic`), Drohnen, Patrouillen & Arbeiter aktiv (`OutpostNpc`), `sperre_vorplatz`, `sperre_osttor`, `sperre_suedtor` alle offen | Bruch der Erzählung ab Sekunde 1: Die Landung "in eine verlassene Ruine" spielt mitten in einem belebten, fertigen Stützpunkt. Freundliche NPCs greifen zudem ungeschützte Gegner am Vorplatz an. |
| **Untere Ebene & Halle (The Porter)** | Geschlossene Türen (`letzte_tuer`, `tuer_rueckweg`), verschlossene Bodenplatte (`bodenplatte_porter`), versiegelte Schleusen (`schleusentor_oben`, `schleusentor_unten`), geschlossene Sperren (`porter_sperre`, `nest_einstieg`) | Alle Tore stehen durch `h2_lower_level` und `h8_down_into_nest` dauerhaft offen; `boden_brechen` ist bereits ausgelöst (Loch im Hallenboden) | Der neue Spieler kann vor H1/H2 beliebig in die Halle, durch die offene Bodenplatte direkt ins Nest fallen oder über das offene `sperre_dach` aufs Dach laufen. Die Spannung der verschlossenen Türen und von H2-08..H2-15 entfällt. |
| **Hof, Ostgeschütz, Uhr & Lautsprecher (H2b)** | In H1: Ruine ohne Reparaturen. In H2b: defektes Ostgeschütz, stehende Uhr, stumme Lautsprecher; Reparaturen machen Fortschritt sichtbar | Hof bereits `Fertig`, K1-Schalter (`uhr_starten`, `a2_welded` usw.) und `WorldTag`-Flags (`Outpost.Repair.*`) schon aktiv | Die drei H2b-Reparaturen wirken optisch bereits erledigt, bevor der neue Spieler ein einziges Teil eingesammelt hat. |
| **Südmauer & Vorplatz bei laufender H7-Welle** | H1/H2 am Tag (`day`), ruhige Erkundung | Falls ein anderer Spieler H7 startet: globales Licht springt auf `night`, Alarmglocken schlagen, Wellen-Gegner strömen durch den Vorplatz | Der neue Spieler in H1 wird im Dunkeln von H7-Wellenmonstern überrannt (auch wenn er nicht als Teilnehmer zählt, teilen Gegner dieselbe Welt). |
| **Aufzug & Dach (`sperre_dach`)** | Dach bis zum Sieg über die Brutmutter gesperrt (`roofGate` zu) | `sperre_dach` steht offen; Aufzug ist freigegeben | H1-Spieler kann sofort auf das End-Dach fahren. |
| **Nest & Brutmutter-Höhle** | Erst ab H8 erreichbar, mit intakten Eierhaufen (`egg_group_0..3`), geschlossenen Nest-Sperren (`nest_sperre`, `nest_letzte_eier`, `nest_ausstieg`) | Alle Nest-Tore offen, `h8_brood_release` / `egg_group_0..3` evtl. bereits ausgelöst oder Brutmutter tot/mitten im Kampf eines anderen Spielers | Neue Spieler stolpern in fremde Bosskämpfe oder eine bereits geleerte Höhle. |

### 2.2 Übersicht nach Hauptquests

| Quest | Konkrete Konflikte bei gleichzeitigem H9-Spieler |
| --- | --- |
| **H1 (`h1_impact`)** | Hof zeigt `Fertig` statt `Ruine` (LKW, Patrouillen, fertige Aufbauten). Alle Tore dahinter sind offen; Spieler kann die lineare Führung nach H1 leicht überspringen. |
| **H2 (`h2_lower_level`)** | **Figuren-Konflikt:** `UOutpostNpcSubsystem::SyncQuestPositionedNpcs` prüft `IsQuestActiveForAnyPlayer`. Ist H9 gleichzeitig aktiv, konkurriert Garritys Dach-Position mit Garritys Vorplatz-/Hallen-Position (erster Treffer in `npcs.json` gewinnt — ein Spieler spricht ins Leere). `letzte_tuer`, `tuer_rueckweg` und `openAfterH2` sind schon offen. |
| **H2b (`h2b_east_gun`, `h2b_clock`, `h2b_speakers`)** | Hof ist schon `Fertig`, K1-Weltzustände der Reparaturen und `Outpost.Repair.*`-Weltmarken sind bereits gesetzt. |
| **H7 (`h7_great_wave`)** | Nur eine globale `ActiveWave`-Instanz und ein globales `night`-Licht. Startet ein neuer Spieler H7 während ein H9-Spieler im fertigen Hof steht, wird der gesamte fertige Hof dunkel und von Monstern überrannt; umgekehrt erlebt H1 die Nacht eines anderen Spielers. |
| **H8 (`h8_down_into_nest`)** | `bodenplatte_porter`, `schleusentor_oben/unten` und alle Nest-Sperren sind schon offen. `AOutpostBossComponent` (Brutmutter) existiert nur einmal in der Welt — ein Reset (`ResetBossEncountersOnWipe`) oder aktiver Kampf eines Spielers beeinflusst jeden anderen im Nest. |
| **H9 (`h9_report`)** | Die H9-Horizontlichter sind seit Nachbesserung Punkt 3 je Spieler getrennt — aber `sperre_dach`, `CourtyardState=Fertig` und Garritys Dach-Position teilen sich trotzdem mit H1–H8 dieselbe Welt. |

---

## 3. Bezug zum Game-Design (`game-design.md`)

`game-design.md` formuliert als Leitlinie:

- **"Zusammen und doch allein"** (Abschnitt 2): Allein vollständig durchspielbar, andere Spieler sind spürbar, niemand wird zwangsweise in eine Gruppe gesteckt.
- **Gemeinsame Phase an derselben Geschichtsstelle** (Abschnitt 4, Große Welle): *"Wer beim Alarm am Vorposten ist und an derselben Stelle der Geschichte steht, kommt zusammen in eine Phase. Jeder bekommt Patience selbst. Ist niemand da, beginnt sie allein."*
- **Dungeons / Brutmutter** (Abschnitt 11): Allein (später mit KI-Begleitern) oder als echte Gruppe, ohne fremde Störer mitten im Bosskampf.

Daraus folgt: **Phasen sollen nicht unnötig zersplittern**, aber **Ankunft/Ruine**, **Vorposten/Aufbau**, **Große Welle**, **Nest/Brutmutter** und **Fertiger Vorposten** dürfen sich gegenseitig weder Tore noch Hof, Licht, NPCs oder Bosse überschreiben. In einer Gruppe zählt dabei die Phase des **Gruppenführers** (wie im Design vorgesehen), und Phasenwechsel dürfen **nie mitten im Kampf** geschehen.

---

## 4. Zwei Architektur-Vorschläge im Vergleich

### Vorschlag A: Leichtgewichtiges Single-World-Phasing (eine Server-Welt, phasengefilterte Sicht & Kollision)

**Idee:** Alle Spieler bleiben auf derselben Server-`UWorld`. Jeder Spieler (bzw. jede Gruppe über den Gruppenführer) hat eine berechnete `EOutpostStoryPhase` (`ArrivalRuine`, `OutpostBuild`, `GreatWave`, `NestBoss`, `FinishedOutpost`).

- **Client-seitige Weltansicht (`AOutpostScene`, `LightState`, `Traffic`):** Der Client rendert Hofzustand (`Ruine`/`Vorposten`/`Fertig`), Beleuchtung, K1-Reparaturschalter und LKW-Verkehr anhand seiner **eigenen** replizierten `PersonalQuestSummary.StoryPhase` statt eines einzigen globalen `AOutpostGameState::CourtyardState`.
- **Tore (`AOutpostGate`):** Kollision und Optik pro Client/Spieler anhand der eigenen freigeschalteten Tore (`MoveIgnoreActor` server- und clientseitig oder getrennte Kollisionsprofile pro Phase) — ein H1-Spieler läuft vor einem geschlossenen `sperre_vorplatz`, während ein H9-Spieler hindurchgeht.
- **NPCs (`UOutpostNpcSubsystem`):** Pro Phase/Questposition existieren getrennte NPC-Instanzen oder Client-Sichtbarkeitsfilter (z. B. Garrity-Vorplatz nur sichtbar für Phase 0/1, Garrity-Dach nur für Phase 4).
- **Relevanz (`IsNetRelevantFor` / `ReplicationGraph`):** Gegner, Bosse, Wellen und Spieler anderer Phasen werden über `PhaseId` im `IsNetRelevantFor`-Check ausgeblendet und ignorieren einander bei Schaden/Aggro/Kollision.

**Vorteile:**
- Kein Serverwechsel, kein Ladebildschirm, kein Umkonfigurieren der Infrastruktur (bleibt ein einziger Dedicated-Server-Prozess und eine Map).
- Gruppenbeitritt wechselt die Phase nahtlos außerhalb des Kampfes durch reines Aktualisieren von `StoryPhase`.
- Nutzt direkt die bereits bestehende `COND_OwnerOnly`-Struktur (`PersonalQuestSummary`).

**Nachteile / Risiken:**
- **Hohe Physik- & KI-Komplexität in einer Welt:** Zwei Spieler in derselben `UWorld` mit unterschiedlicher Tor-Kollision (`sperre_vorplatz` offen vs. zu), unterschiedlichen Boss-Instanzen (zwei Brutmütter übereinander am selben Ort) und NavMesh-Unterschieden (Bodenplatte offen vs. geschlossen) erfordern strikte Kollisions-/Aggro-/Projektilebenen-Trennung (`PhaseId` in jedem Trace, jeder Granate, jedem `TActorIterator`, jedem `AOutpostEnemy::Tick` und jedem `AOutpostCharacter`-Schuss!).
- Ein vergessener `PhaseId`-Filter in irgendeinem Trace oder Splash-Angriff führt sofort zu unsichtbaren Treffern oder Geister-Gegnern.
- `AOutpostCharacter` (abgenommenes Schießen `7f5a804`) müsste für Phasen-Filterung bei Schüssen/Traces angefasst werden — hohes Risiko gegenüber dem unantastbaren Abschnitt 2 aus `uebergabe-programmierung.md`!

**Geschätzter Aufwand:** Mittel bis hoch (ca. 4–6 Arbeitstage + gründlicher Regressions- und Physiktest), mittleres bis hohes Risiko für subtile Cross-Phase-Lecks und Berührung des Schieß-Codes.

---

### Vorschlag B: Getrennte Server-Phasen-Welten / Seamless-Instanzen je Geschichtsabschnitt

**Idee:** Der Server hält (oder startet bei Bedarf) sauber getrennte `UWorld`-Instanzen — entweder als eigenständige Dedicated-Server-Instanzen pro Phase hinter einem kleinen Vermittler/Routing oder als getrennte Maps/Server-Slots:

1. **Phase 1 — Ankunft & Befreiung (`H1–H2`, `Ruine`):** Neue Spieler und kleine Gruppen erleben die unberührte Ruine, verschlossene Tore, Garrity am Vorplatz und The Porter ohne Fremdstörung.
2. **Phase 2 — Aufbau & Große Welle (`H2b–H7`, `Vorposten`):** Reparaturen, Nacht und Große Welle — Spieler an derselben Geschichtsstelle erleben die Welle gemeinsam (genau wie in `game-design.md` beschrieben).
3. **Phase 3 — Nest & Brutmutter (`H8`, Gruppen-/Solo-Instanz):** Ab Betreten der Bodenplatte / des Aufzugs ins Nest erhält der Spieler oder seine Gruppe eine saubere Nest-Instanz mit eigener Brutmutter, Eiern und Wipe-Reset.
4. **Phase 4 — Fertiger Vorposten (`H9+`, `Fertig`):** Der soziale Treffpunkt für alle fertigen Spieler mit LKW-Verkehr, Patrouillen, Garrity auf dem Dach und gemeinsamen Ausflügen.

Übergänge erfolgen **ausschließlich an natürlichen, kampffreien Übergangspunkten** (z. B. nach H2-Abschluss beim Torwechsel, beim Betreten des Aufzugs ins Nest, beim Verlassen des Nests nach der Brutmutter) per `ClientTravel` mit bestehender Token-Auth und serverseitigem Spielstand (Quest + Inventar + Ort sind seit KO1-2 bereits serverseitig je Spieler persistent!).

**Vorteile:**
- **100 % saubere Trennung** von Physik, NavMesh, Toren, Hofzustand, Beleuchtung, NPCs, Bossen, Wellen und Trefferabfragen — **null** Änderungen am abgenommenen Schieß- und Bewegungs-Code (`7f5a804`)!
- Jeder bereits bestehende Code (`AOutpostScene`, `AOutpostGate`, `AOutpostNpc`, `AOutpostBossComponent`, `ActiveWave`, `UOutpostTrafficSubsystem`) funktioniert unverändert pro Phasen-Welt weiter.
- Ein H9-Spieler stört niemals einen H1-Spieler; zwei Gruppen können gleichzeitig getrennte Brutmütter bekämpfen; H7-Nacht betrifft nur Phase-2-Spieler.
- Passt direkt zur ohnehin geplanten Dungeon-Architektur (`game-design.md` Abschnitt 11: Nest als eigener Dungeon) und nutzt die fertige per-Spieler-Server-Persistenz.

**Nachteile / Risiken:**
- Kurzer Übergang / `ClientTravel` beim Phasenwechsel (ca. 1–3 s, muss sauber kaschiert werden — z. B. Aufzugfahrt oder Tor-Blende — und darf nie mitten im Kampf passieren).
- Betrieb benötigt entweder Multi-Port-Dedicated-Server-Prozesse (z. B. 3–4 feste Phasen-Prozesse oder On-Demand-Instanzierung für Nest) plus ein leichtgewichtiges Phase-Routing (welcher Port für welche Phase/Gruppe) und gemeinsame Spielstands-Ablage (Dateisystem/Shared Volume).
- Gruppenbeitritt mit gemischtem Fortschritt muss den Mitspieler per `ClientTravel` in die Phase des Gruppenführers mitnehmen (und beim Verlassen zurückführen).

**Geschätzter Aufwand:**
- **Minimal-Ausbau (3 feste Phasen-Server auf einem Host: `Ruine/H1–H2`, `Vorposten/H2b–H8`, `Fertig/H9+` + automatisches Routing beim Login/Übergang):** ca. 2–3 Arbeitstage im Code + einfache Server-Startkonfiguration, **sehr geringes Risiko** für bestehendes Gameplay.
- **Voll-Ausbau (zusätzliche On-Demand-Nest-Instanzen pro Gruppe für H8):** weitere 2–3 Arbeitstage.

---

## 5. Kurzvergleich als Entscheidungsgrundlage

| Kriterium | Vorschlag A (Single-World-Phasing) | Vorschlag B (Getrennte Phasen-Instanzen) |
| --- | --- | --- |
| **Eingriff in abgenommenes Gunplay (`7f5a804`)** | Ja (Traces/Projektile brauchen `PhaseId`) | **Nein** (bleibt unberührt) |
| **Tore, NavMesh, Bodenplatte, Bosse** | Komplex (Kollisions-/KI-Filter überall nötig) | **Sofort sauber getrennt** |
| **Garrity-Position & NPCs** | Doppelte/gefilterte NPCs pro Phase nötig | **Bestehende Logik reicht aus** |
| **Ladezeit beim Phasenwechsel** | Keine | Kurzer `ClientTravel` an 2–3 Story-Schnitten |
| **Server-Betrieb** | 1 Prozess | 3–4 Prozesse auf demselben Host (Shared Save-Dir) |
| **Gesamtaufwand & Risiko** | 4–6 Tage, **hohes** Regressionsrisiko | 2–3 Tage (fest) / 4–6 Tage (+Nest-Instanz), **geringes** Risiko |
