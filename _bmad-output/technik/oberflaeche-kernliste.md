# Lückenprüfung Oberfläche für den Spielkern (M1)

**Stand:** 2027-01-02 (geprüft gegen `origin/jam/spiel a736475` sowie `origin/main` `interface.md`, `entscheidungen.md` und `story/hauptquests.md` H1, H2, H2b, H7, H8, H9).
**Legende:**
- **vorhanden** — vollständig umgesetzt und angebunden (mit Dateiangabe)
- **teilweise** — vorhanden, aber mit konkreter Kern-Lücke (wird in den folgenden Gruppen geschlossen)
- **fehlt** — fehlt für den Spielkern noch (wird in den folgenden Gruppen geschlossen)
- **wartet auf den User** — Design/Freigabe offen, ausdrücklich noch **nicht** bauen

---

## 1. Bildschirm im Kampf (`interface.md` + `entscheidungen.md`)

| Element | Kern | Status | Datei / Befund |
| --- | --- | --- | --- |
| Freie Mitte (Fadenkreuz je Waffe, Treffer, Schadensrichtung) | Ja | **vorhanden** | `game/Source/Outpost/OutpostHud.cpp`, `game/Content/Data/hud.json` |
| Unten links/Mitte: Leben, Ausweich-Ladungen, Haltung (`Linie` & `Leiste`) | Ja | **vorhanden** | `game/Source/Outpost/OutpostHud.cpp` (Voreinstellung `Linie`, umschaltbar auf `Leiste`) |
| Unten rechts: Munition (Zahl/Striche/beides), aktive Waffe, 2. Waffensatz, Pistole | Ja | **teilweise** | `OutpostHud.cpp:4383` zeigt `ActiveWeapon.Name` roh aus `weapons.json` (`Sturmgewehr` / `Dienstpistole` auch im englischen Spiel) → in Gruppe 4 zweisprachig auflösen |
| Brille (`N`) und Gerät (`G`) links unter Leben (nur wenn aktiv/benutzbar angelegt) | Ja | **teilweise** | `OutpostHud.cpp:4775` zeigt stets Tastatur-Tasten (`N`/`G`) statt Controller-D-Pad bei aktivem Gamepad → in Gruppe 1 fixen |
| Oben Mitte: Boss-Leiste (Name, Leben, Phase) & helle Papierkarte für angekündigte Angriffe | Ja | **fehlt** | `AOutpostBoss` repliziert `BossKind`, `ActivePhaseNumber`, `BossAction`, `Health/MaxHealth`, aber `OutpostHud` zeichnet weder Boss-Leiste noch Papierkarte → **Gruppe 1 (Prio 1)** |
| H7 Wellen-Anzeige (Warnphase, laufende Welle, verbleibende Gegner, Durchbrüche) | Ja | **fehlt** | `AOutpostQuestState::GetWaveState()` ist repliziert, aber im HUD nicht sichtbar → **Gruppe 1 (Prio 1)** |
| Oben rechts: Minimap mit Questzielen, Nummerierung (1–3) & Ebenenwechsel | Ja | **vorhanden** | `game/Source/Outpost/OutpostHud.cpp`, `OutpostMap.*`, `OutpostQuestUi.cpp` |
| Rechts: Questanzeige (1–3 verfolgte Quests, Rauten 1–3, Schritte, Entfernung) | Ja | **vorhanden** | `game/Source/Outpost/OutpostHud.cpp` (live aus `AOutpostQuestState` auch in Shipping) |
| Gebietsname (3 s oben, im Kampf verzögert, Soldaten-Spitzname darunter) | Ja | **vorhanden** | `game/Source/Outpost/OutpostQuestUi.cpp`, `game/Content/Data/quest_ui.json` |
| Oben links: Eigene Zustände & Fähigkeitenleiste (9 Plätze) | Ja | **teilweise** | HUD-Slots/Renderer in `OutpostHud.cpp` vorhanden; echte Gameplay-Fähigkeiten/Zustände sind noch nicht in `jam/spiel` angebunden (Platzhalter in Shipping sauber ausgeblendet) |
| Benutzen-Hinweis in der Welt (`E` / `X halten` + Aktion) | Ja | **teilweise** | `OutpostHud.cpp:4747` prüft nur Quest-Interaktionen; **Leiter** (`CanMountNearbyLadder`/`IsClimbing`) und **Nachschubkiste** (`SupplyCrates`) fehlen → **Gruppe 1** |
| Untertitel mit Sprechername (pro Spieler isoliert, Größe/Aus einstellbar) | Ja | **vorhanden** | `game/Source/Outpost/OutpostHud.cpp` (persönlich nach `LocalPlayerKey`, globale Rufe `<= PriorityCallout`) |
| Visuelle Ton-Hinweise für Spielen ohne Ton | Ja | **vorhanden** | `game/Source/Outpost/OutpostAudio.cpp`, `OutpostHud.cpp` |
| Automatischer Gerätewechsel (Tastatur/Maus ↔ Controller) live im Spiel | Ja | **teilweise** | `UOutpostMenuSubsystem::bLastInputWasGamepad` aktualisierte sich nur im Menü, nicht im `UOutpostInputRouter` während des Spielens → **Gruppe 1** |
| Schadenszahlen (abschaltbar) / Gegnernamen über Kopf | Ja | **teilweise** | Einstellung `DamageNumbers` in `OutpostSettings.h` vorhanden; Welt-Einblendung im HUD optional nach Anschluss durch Kampfsystem |
| Erfahrungsleiste, Gruppe/KI-Begleiter, Chat, gemalte Baukasten-HUD-Varianten, Missionspatches | Später | **später (nicht Kern)** | Bewusst zurückgestellt laut `interface.md` |

---

## 2. Fenster & Menüs (`interface.md` + `entscheidungen.md`)

| Fenster / Menü | Kern | Status | Datei / Befund |
| --- | --- | --- | --- |
| Hauptmenü (Hintergrund, Schriftzug, pendelnde Marken, Sitzungssuche/Abbrechen, Offline-Angebot) | Ja | **vorhanden** | `game/Source/Outpost/OutpostMenu.cpp`, `game/Content/Data/menu.json` |
| Escape-Menü (Spiel läuft weiter, Weiter, Einstellungen, Feststecken servergeprüft, Hauptmenü, Beenden) | Ja | **vorhanden** | `game/Source/Outpost/OutpostMenu.cpp`, `UOutpostUnstuckComponent` |
| Einstellungen (Display + 15-s-Bestätigung, 4 Grafikstufen + Selbstschutz, Sound, Controls + Konflikte, Interface, Comfort, Language) | Ja | **vorhanden** | `game/Source/Outpost/OutpostSettings.cpp`, `OutpostQuality.cpp`, `OutpostMenu.cpp` |
| Mitwirkende (live aus `credits.txt`, dynamisches Prüfskript `check_credits.py`) | Ja | **vorhanden** | `game/Content/Data/credits.txt`, `OutpostMenu.cpp`, `OutpostEndingUi.cpp` |
| Figur erstellen (Charakter-Editor) | Ja (einfach) | **wartet auf den User** | Noch kein Entwurf / keine Freigabe — **nicht bauen** |
| Interface anpassen („Edit interface“ / Verschiebemodus) | Ja (später) | **wartet auf den User** | Noch kein Entwurf / keine Freigabe — **nicht bauen** |
| Figur (`C`), Tasche (`B`), Ansehen (`F`) — verschiebbare Fenster, Raster, Drehen, Boxen, 3D-Ansicht, Umbau, Seele aufwerten | Ja | **teilweise** | `game/Source/Outpost/OutpostInventoryUi.cpp`, `inventory_ui.json`. **Lücken:** Box-Namen, Item-Effekte, `soulBonusPool`-Labels und Item-Namen aus `items.json` erscheinen auf Deutsch teilweise noch auf Englisch (Gruppe 4); 720p-Schriftgrößen anheben (Gruppe 3). |
| Questbuch (`L`) — Liste, Ortsbild, Schritte, Verfolgen (max. 3), H2b als Gruppe | Ja | **teilweise** | `game/Source/Outpost/OutpostQuestUi.cpp`, `quest_ui.json`. **Lücken:** rechter Controller-Stick für Detail-Scroll und `View` zum Schließen + 720p-Schriften (Gruppe 3). |
| Karte (`M`) — Zoom, Ebenenwechsel, Questziele, Suchkreise, Übergänge aus `graybox.json`, unbekannte Gebiete | Ja | **teilweise** | `game/Source/Outpost/OutpostHud.cpp`, `OutpostMap.*`, `OutpostQuestUi.cpp`. **Lücken:** Controller-Schwenk per linkem Stick (`OnAnalogValueChanged` fehlte bei offener Karte!), Ebenenwechsel `LB`/`RB` und Zentrieren `Y` fehlen (Gruppe 3); hardcodiertes `"The Lenience"` lokalisieren (Gruppe 4). |
| Gespräch (I6a) — Live-Dialogkanal, Sprecherkamera, Auto, Skip, Log, H2-14 Gesten, Schadensschutz | Ja | **teilweise** | `game/Source/Outpost/OutpostConversationUi.cpp`, `conversation_ui.json`. **Lücken:** Analog-Stick-Navigation (Antworten/Log) fehlt (Gruppe 3); hardcodiertes `"Kopf schütteln"` aus JSON laden (Gruppe 4). |
| Tod, Rettungsdrohne & Serum (I6b) — Trefferliste, Gegentipp, Drohnenflug, Autopilot, Boss-Warteregel, 3-s-Schutz | Ja | **teilweise** | `game/Source/Outpost/OutpostDeathUi.cpp`, `death_ui.json`, angebunden an `OutpostRescue.*` (`2c38b8b`). **Lücken:** Gegner-/Angriffsnamen aus `enemies.json` erscheinen im englischen Spiel teils auf Deutsch (`Läufer`, `Spucker`, `Die Brutmutter`) (Gruppe 4); kurzer Einmal-Hinweis beim ersten Drohnenflug für das Serum (Gruppe 2). |
| Ende mit Live-Dachszene, Titel `412 → 411`, Abspann & Schlussbildschirm (I6c) | Ja | **teilweise** | `game/Source/Outpost/OutpostEndingUi.cpp`, `ending_ui.json`. **Lücken:** Controller-Analogstick für Schlussknöpfe & manuelles Abspann-Scrollen (reduzierte Bewegung) fehlt (Gruppe 3). |
| Fähigkeiten-Fenster, Skilltree, Berufe, Händler/Priester/Werkbank, Gruppe/Dungeon, Freunde | Später | **später (nicht Kern)** | Laut `interface.md` erst nach dem Kern |

---

## 3. Abgleich mit den Kern-Hauptquests (`story/hauptquests.md`)

| Quest | Benötigte Oberfläche im Ablauf | Status | Befund |
| --- | --- | --- | --- |
| **H1 Aufschlag** | „Take a rifle“ Benutzen-Hinweis, kein Ziel bis 1. Monster liegt, dann „Find the squad“, „Raise the sign“, Erststart-Orientierung (Bewegen/Aufheben/Zielen/Ausweichen) | **teilweise** | Quest-Prompts & Untertitel funktionieren; einmalige Einstiegshinweise fehlen (**Gruppe 2**). |
| **H2 Untere Ebene** | Miniboss **The Porter** (Boss-Leiste + Angriffsansage), „Open the last door“, Gespräch „Die letzte Tür“ inkl. **H2-14 Spare-Gesten** | **teilweise** | Gespräch & H2-14-Gesten laufen; Boss-Leiste & Angriffsansage für The Porter fehlen (**Gruppe 1**). |
| **H2b Aufbau** | Ein gemeinsamer Eintrag im Questbuch, 3 Reparatur-Ziele (`east gun`, `clock`, `speakers`) mit Benutzen-Hinweis & kurzem Reparatur-Hinweis | **teilweise** | Gruppierung & Quest-Prompts vorhanden; einmaliger Reparatur-Hinweis fehlt (**Gruppe 2**). |
| **H7 Die Welle** | Wellen-Anzeige (Warnung/Stufen/Gegner), „Take the heavy gun“ (Patience) + Waffenwechsel-Hinweis, „Bring the rifle to the Tender“ | **teilweise** | Quest-Schritte laufen; Wellen-Anzeige (**Gruppe 1**) und Waffenwechsel-Hinweis (**Gruppe 2**) fehlen. |
| **H8 Hinunter** | Abstieg ins Nest (Kartenübergang), Brille/Gerät im Dunkeln, **Brood Mother** (Boss-Leiste, Phasen 1–3, Schrei-Deckungs-Ansage), Tod/Drohne mit Boss-Warteregel | **teilweise** | Übergang, Brille/Gerät & Tod-Anzeige vorhanden; Boss-Leiste & Schrei-Papierkarte fehlen (**Gruppe 1**); Brille/Gerät-Gamepad-Beschriftung (**Gruppe 1**). |
| **H9 Meldung** | Live-Dachszene ab `H9-07`, Cast auf Dach, 3 Fernlichter nach `H9-11` vor `H9-12`, Titel `412 → 411`, Abspann (`credits.txt` + 6 Bilder), Schlussbildschirm | **vorhanden** | Vollständig angebunden (`4f494df`, `7ac11e4`); Controller-Analogstick im Abspann/Schluss in **Gruppe 3**. |

---

## 4. Querschnittsprüfung (Punkte 2, 3, 4)

### Punkt 2 — Erste Minuten eines neuen Spielers (9 Themen)
Fehlende kontextbezogene, **einmalige**, **abschaltbare** Kurzeinblendungen (1 Zeile, kein Textfenster, keine Pause, Taste des gerade benutzten Geräts):
1. **Bewegen** (`WASD` / `Linker Stick`) — fehlt → Gruppe 2
2. **Zielen** (`Rechtsklick` / `LT`) — fehlt → Gruppe 2
3. **Ausweichen** (`Alt` / `B`) — fehlt → Gruppe 2
4. **Aufheben** (`E` / `X halten`, ergänzt den Live-Prompt) — teilweise → Gruppe 2
5. **Waffenwechsel** (`Q` / `Y` sobald 2 Waffen vorhanden) — fehlt → Gruppe 2
6. **Reparieren** (`E` / `X halten` bei H2b-Stationen) — teilweise → Gruppe 2
7. **Leiter** (`E` / `X halten` zum Steigen, `Leertaste` / `A` zum Loslassen) — fehlt (auch im Live-Prompt!) → Gruppe 1 & 2
8. **Nachschubkiste** (`E` / `X halten` in Reichweite) — fehlt (auch im Live-Prompt!) → Gruppe 1 & 2
9. **Serum** (im ersten Drohnenflug: zum Körper fliegen & `E` / `A` halten) — teilweise → Gruppe 2

### Punkt 3 — Controller-Bedienung, Fokus & `1280 × 720`
- **Controller-Lücken:** Weltkarte (`M`) ohne Analog-Stick-Schwenk / `LB`+`RB` Ebenen / `Y` Zentrieren; Gespräch (I6a) ohne Analog-Stick für Antworten/Log; Ende/Abspann (I6c) ohne Analog-Stick für Schlussknöpfe & manuelles Scrollen; Questbuch (`L`) ohne rechten Stick für Detail-Scroll.
- **`1280 × 720` (`Scale = 0,667`):** `OutpostHud.cpp` (`Max(7.f, ...)`), `OutpostMenu.cpp` (`Max(8.f, ...)`), `OutpostInventoryUi.cpp` (`Max(8.f, ...)`), `OutpostQuestUi.cpp` (`Max(8.f, ...)`), `OutpostDeathUi.cpp`, `OutpostConversationUi.cpp` und `OutpostEndingUi.cpp` skalieren kleine Schriften teils auf `8–10 pt` herunter → lesbare 720p-Mindestgrößen (`>= 10,5–12 pt`) und 720p-Layout-Tests in Gruppe 3.

### Punkt 4 — Platzhalter, Sprachreinheit (EN ↔ DE) & Verbotenes Wort „Demo“
- **Verbotenes Wort „Demo“:** `0` Treffer in `game/Content/Data/*.json`, `credits.txt` und C++-UI-Dateien.
- **Platzhalter:** `0` Platzhaltertexte (`TODO`, `TBD`, `[Team name]`, `Lorem`, …); `"Recruit Dummy"` in `items.json:67` ist ein regulärer Gegenstand (Lockvogel-Attrappe).
- **Sprachmischung (echte Funde!):**
  - `weapons.json`: `"Sturmgewehr"`, `"Dienstpistole"`, `"Ohne Visier"`, `"Rotpunkt"`, `"Fernrohr 4-fach"` (Deutsch im englischen Spiel!)
  - `bosses.json` / `enemies.json`: `"Die Brutmutter"`, `"Läufer"`, `"Alter Läufer"`, `"Spucker"`, `"Ätzspucker"`, `"Hirte"`, `"Schütze"`, `"Eierhaufen"` (Deutsch im englischen Spiel!) und `"The Porter"` (Englisch im deutschen Spiel)
  - `items.json`: Box-Namen (`Weapon Case`, `Armour Trunk`, …), `soulBonusPool`-Labels (`Weakspot %`, …), Item-Effekte (`Press G. Draws enemies...`) und Item-Namen sind nur auf Englisch vorhanden (Englisch im deutschen Spiel!)
  - `OutpostConversationUi.cpp`: hardcodiertes `TEXT("Kopf schütteln")` statt Lokalisierungsschlüssel
  - `OutpostHud.cpp:3541`: hardcodiertes `TEXT("The Lenience")`
  - → Alle in **Gruppe 4** sauber in der UI-Schicht zweisprachig auflösen (ohne fremde JSON-Parser zu brechen) + automatischer Gesamt-Test über alle Textdateien.

---

## 5. Reihenfolge der Umsetzung & Abschlussstatus (je Gruppe eigener Commit & Push)

1. **Gruppe 1 (Spielkern-HUD) — erledigt (`9393d7f`):** Boss-Leiste + helle Papierkarte für Angriffsansagen (H2 Porter, H8 Brood Mother), H7 Wellen-Anzeige (`WaveWarning`/`WaveActive`/`WaveBreaches`/`WaveRetry`), Live-Benutzen-Hinweise für Leiter & Nachschubkiste, Live-Gerätewechsel (`UOutpostInputRouter` → alle UI-Subsysteme) inkl. Brille/Gerät-Gamepad-Tasten.
2. **Gruppe 2 (Erste Minuten) — erledigt (`f2b4efe`):** Einmalige, abschaltbare Kurzeinblendungen (`FOutpostOnboardingHintController` + `bShowControlHints` in Einstellungen → Interface + persistierte `SeenControlHintIds`) für alle 9 Einstiegsmomente (`Move`, `Pickup`, `Aim`, `Dodge`, `SwapWeapon`, `Repair`, `Ladder`, `SupplyCrate`, `Serum`) mit aktiver Gerätetaste, kein Textfenster, keine Pause.
3. **Gruppe 3 (Controller & 1280 × 720) — erledigt (`68aa30d`):** Analog-Stick- & Voll-Controller-Bedienung für Weltkarte (Linker Stick schwenken, `Y` zentrieren, `X` Zoomstufen, `LB`/`RB`/`A` Questziele), Gespräch (Analog-Stick Antworten/Log), Ende/Abspann (Analog-Stick Schlussknöpfe & manuelles Scrollen) und Questbuch (`View` schließen + rechter Stick) + 720p-Schrift-Mindestgrößen (`>= 10,5–12 pt`) über alle 7 Slate-Bildschirme + `1280 × 720` in HUD-/Menü-Layout-Tests.
4. **Gruppe 4 (Sprachreinheit & Gesamt-Test) — erledigt (folgender Commit):** Zweispachige Auflösung der Waffen-, Boss-, Gegner-, Angriffs- und Stat-Texte (`OutpostHud`, `OutpostDeathUi`, `OutpostInventoryUi`, `OutpostConversationUi`), Entfernen hardcodierter Texte + automatischer Gesamt-Test `Outpost.JamRules.AllTextFilesCleanLocalizationAndNoDemo` über alle `.json`/`.txt`-Dateien unter `Content/Data/`.

**Weiterhin bewusst „wartet auf den User“ (nicht gebaut):** Figur erstellen (Charakter-Editor) und Interface anpassen („Edit interface“).
