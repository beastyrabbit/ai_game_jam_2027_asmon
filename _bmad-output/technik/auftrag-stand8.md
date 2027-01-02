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
