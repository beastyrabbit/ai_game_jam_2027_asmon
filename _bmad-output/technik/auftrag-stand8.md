# Auftrag S8: Achter gemeinsamer Stand

Der siebte Stand ist abgeschlossen: `jam/spiel` b293a54, auf dem Mac mit Unreal 5.8 gebaut, **164 von 168 Tests grün, kein Absturz**. Von den vier roten liegen zwei nur an Unreal 5.8, zwei sind falsche Tests (siehe unten).

## Zusammenführen

Branch `jam/stand8`, Basis `origin/jam/spiel` b293a54. Jeder Zweig kommt als eigener Merge-Commit hinein, in dieser Reihenfolge. Nichts umschreiben, nichts zusammenquetschen, keine neuen Funktionen.

1. `jam/fix-hauptweg` 96c4c83
2. `jam/fix-koop` 2c1be8c. Konflikte in `OutpostGameMode.cpp`, `OutpostHud.h` und `OutpostQuest.cpp`. **Nach diesem Schritt pushen und melden**, der Mac baut diesen Zwischenstand sofort.
3. `jam/nebenquests` f99eef9. Konflikte in `OutpostQuest.cpp` und `OutpostPlaytestBot.cpp`.
4. `jam/drohnen-code` 976be58. Konflikte in Menü, HUD, Eingabe und `OutpostQuestController.*`. Danach wieder pushen und melden.

5. `jam/zielhaltung` bbc0b49, lässt sich ohne Konflikt übernehmen. Die Nachmessung in Blender läuft nebenher.
6. Aus `jam/probebau` die zwei Testkorrekturen e68ec4c und 3cd9c14.

Worauf es ankommt:

- **Ein Konflikt ist erst gelöst, wenn das Verhalten beider Seiten noch da ist.** Nie eine Seite pauschal nehmen. Zu jedem Konflikt ein Satz in `technik/uebergabe-stand8.md`: was wollte jede Seite, wie ist es jetzt gelöst.
- Auch Stellen prüfen, an denen Git keinen Konflikt meldet, die sich aber widersprechen können: Anmelden und Ort laden in `OutpostGameMode` (Sperre am Nordtor, Ort auf dem Server), Dialoge der großen Welle (Koop: alle Teilnehmer, Hauptweg: H7-09 bis H7-13), vorgemerkte Abschüsse in H1, Zurücksetzen von Bossen, Licht nach H7, neues Spiel mit Speicher je Spieler, Taste E zwischen Werkbank, Kisten, Nebenquests und Einladungen, Belegung am Controller.
- JSON-Dateien danach auf Gültigkeit und doppelte Schlüssel prüfen, Testnamen auf Doppelungen.
- Ohne Unreal wie ein Compiler prüfen: geänderte Signaturen an allen Aufrufstellen, Deklaration und Definition, Includes, UHT, `GetLifetimeReplicatedProps`.
- Schießgefühl 7f5a804 bleibt unberührt.

## Zwei falsche Tests, macht der Probebau

1. `RealWorldTicksFullMagAndReloadViaInput`: In 7f5a804 reicht der Blickwinkel von 100 bis 62 Grad, die Mitte ist **81**, nicht 80. Der Test bekommt 81. Am Spiel ändert sich nichts. [Main, am Code von 7f5a804 geprüft]
2. `ReviewRound3SoloMenuWeaponsFlagsAndSpawns`: Patience hat inzwischen einen eigenen Platz, das normale Gewehr bleibt daneben ausgerüstet. Die alten Erwartungen daran anpassen. Alles andere im Test bleibt.

## Danach

Bauen und alle Tests auf dem Mac, frische Gegenprüfung durch einen eigenen Thread, dann geht der Stand nach `jam/spiel` und an Bau und Test.

## Erster Bau von f69145d auf dem Mac

Zwischenstand 1 (Hauptweg und Koop) ist auf `jam/stand8` f69145d. Der Editor kompiliert noch nicht, es fehlen nur Kleinigkeiten. Zuerst beheben, dann mit den Nebenquests weitermachen:

| Datei | Zeile | Meldung |
| --- | --- | --- |
| `OutpostConversationUi.cpp` | 1193, 1426, 1699 | `FOutpostConversationChoice` hat kein `Tag`, das Feld heißt `ChoiceTag` |
| `OutpostGameMode.cpp` | 62 | `AOutpostGate::FindGate` will `UWorld*`, übergeben wird `const UWorld*` |
| `Tests/OutpostCoopTests.cpp` | 930, 937 | eine Funktion ohne Rückgabewert wird als Bedingung benutzt |
| `Tests/OutpostMenuTests.cpp` | 943, 1035 | `SetSuppressTravelAndExitForTests` gibt es in `UOutpostSessionSubsystem` nicht |
| `Tests/OutpostQuestTests.cpp` | 4510, 4550 | `UOutpostRescueSubsystem` hat kein `Tick` |
| `Tests/OutpostQuestTests.cpp` | 4797 | `FindSafeSpawnTransform` ist privat |

Der Compiler hört je Datei irgendwann auf, es können also weitere Meldungen folgen. Die Felder und Funktionen in der echten Deklaration nachsehen, nicht raten.

## Nachbesserung nach der Gegenprüfung von e5f59c3

Frische Gegenprüfung durch Gemini Neon, nur gelesen. **Beim Zusammenführen ging nichts verloren**, von den 21 Nachbesserungen an Hauptweg und Koop sind 17 ganz erledigt. Allein ist kein Blocker im Hauptweg zu sehen. Die Teile stören sich aber an einigen Stellen. Main hat 1, 3, 4, 5a, 5c, 8 und 9 am Code bestätigt. Zeilen gelten für e5f59c3.

1. **Hoch: Am Controller lässt sich keine Einladung annehmen** (`OutpostInventoryUi.cpp:957`). Das Inventar greift sich Steuerkreuz rechts vor allen anderen, auch mit gehaltener Schultertaste. Die Tasche am Controller über `OutpostInputRouter` binden wie das Questbuch. Dieselbe Falle bei den übrigen fest eingebauten Tasten der Fenster suchen.
2. **Hoch: Mitspieler sehen keinen Hinweis "E" bei Nebenquest-Angeboten** (`OutpostQuest.cpp:10355`, `OutpostHud.cpp:1278`). Angebote mit übertragen. Reihenfolge überall gleich wie auf dem Server: Hauptquest, laufende Nebenquest, Angebot, erst dann der Abstand.
3. **Hoch: Kein Hinweis "E" an der Drohnen-Werkbank** (`OutpostHud.cpp:5855`). Eigener Hinweis, nur wenn kein anderer näher liegt und die Werkbank wirklich verfügbar ist.
4. **Mittel: N39 startet nach dem Abschluss von selbst neu** (`OutpostQuest.cpp:6513`). Nach dem ersten Abschluss nur noch am Aushang.
5. **Mittel: unnötige Arbeit in jedem Bild**
   - a) `IsSideQuestContextSuppressedForPlayer` (`OutpostQuest.cpp:11689`) nimmt die Liste der aktiven Bosse statt aller Gegner.
   - b) Begleitdrohne (`OutpostCompanionDrone.cpp:225, 836, 1143`, `OutpostHud.cpp:6267`): Abgleich viermal pro Sekunde, das Schweben nur beim Client auf dem Modell statt auf der übertragenen Position, eigene Drohne merken statt suchen.
   - c) Schießstand (`OutpostQuest.cpp:12505`): nur bei voller Sekunde, Treffer, Start und Ende übertragen.
6. **Mittel: Server** (`OutpostQuest.cpp:7743`, `OutpostNpc.cpp:1860`): Das Rauschen vor H7-27 spielt jeder Client selbst. R-02 geht nur an die Teilnehmer der Welle.
7. **Niedrig:** Werkbank schließt auch, wenn das Menü aufgeht (`OutpostDroneBench.cpp:1400`). "Neues Spiel" räumt auch Begleitdrohne und Wartezeit ab.
8. **Niedrig: Patience** (`OutpostQuest.cpp:8558`): Ein schon angebrochenes Magazin zählt nicht als erste Salve.
9. **Baupläne für Gleaner und Watchbill** (`OutpostQuest.cpp:7521`): Auf dem Server zählt nur der eigene Fortschritt, nicht der Zustand der Welt. Sonst bekommt ein Neuer in H1 beide geschenkt. Allein bleibt es, wie es ist. [Main]

Die roten Tests aus dem ersten vollen Lauf (188 von 214 grün, kein Absturz) meldet der Probebau. Erst klären, ob Spiel oder Test falsch ist, nie eine Erwartung lockern, damit es grün wird. Je Ursache ein Commit. Zu 1 bis 4 und 9 ein Test über den echten Weg.
