# Codeprüfung OutpostEvents, Commit 24ce398

Nur gelesen. Branch `jam/spiel`, Diff `c4bbc70..24ce398`. Vorgabe: `jam/welt` `einbau.md` Abschnitt Auslöser und Bewegung, plus `raeumer.md`. Engine-Belege von Unreal Engine 5.9.0-release. In diesem Worktree liegt der Spielcode nicht, deshalb kein eigener Kompilierlauf.

## Sichere Funde

### 1. Spieler können im fahrenden Räumschild stecken bleiben

Schwere: hoch im Mehrspieler und für eingeklemmte Spieler.

- Datei: `game/Source/Outpost/OutpostEvents.cpp`, Zeilen 659–690 und 713–716
- Ist: Während des Schubs sucht der Server einen freien Platz 140 cm seitlich. `FindTeleportSpot` darf den Ort verschieben. Wenn kein Platz frei ist oder der neue Ort weiter als 260 cm liegt, bleibt die Figur stehen. Das Schild und der Stamm bewegen sich trotzdem weiter.
- Folge: Wer in der Bahn steht und seitlich nicht ausweichen kann, wird vom Schild erfasst oder eingeklemmt.
- Kleinster Fix: Wenn der erste Teleport scheitert, weitere Seiten- und Rückwärtspunkte prüfen. Wenn nichts frei ist, die Figur entlang der Schildnormalen aus der Kollision schieben, statt sie stehen zu lassen.

Beleg Engine, Tag 5.9.0-release:

- [LevelActor.cpp, FindTeleportSpot](https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Source/Runtime/Engine/Private/LevelActor.cpp): Findet einen freien Ort. Scheitert die Suche, setzt sie `TestLocation` auf den alten Wert zurück und gibt false zurück.
- [Actor.cpp, SetActorLocation](https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Source/Runtime/Engine/Private/Actor.cpp): Bewegt die Figur. Mit `bSweep=false` sucht sie selbst keinen freien Platz.
- [World.h](https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Source/Runtime/Engine/Classes/Engine/World.h): Deklaration von `FindTeleportSpot`.

### 2. Luke bekommt Kollision erst in der Endlage, kann Figuren einschließen

Schwere: mittel.

- Datei: `game/Source/Outpost/OutpostEvents.cpp`, Zeilen 643–644
- Vorgabe: Kollision erst in der Endlage. Das ist so gebaut. Die 39 Schlüssel enden bei 0,633 Sekunden, Endlage Roll 90.
- Folge: Während dieser knappen Zeit hat die Luke keine Kollision. Wer in dieser Zeit auf die Endlage läuft, kann in der liegenden Luke stecken, sobald die Kollision angeht.
- Kleinster Fix: Vor dem Einschalten prüfen, ob eine Figur die Endlage schneidet, und sie zur Seite setzen.

Beleg Engine: [PrimitiveComponent.h, SetCollisionEnabled](https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Source/Runtime/Engine/Classes/Components/PrimitiveComponent.h)

## Geprüft, kein Fehler

### Uhrzeiger

Eine erste Lesart hielt `FQuat Spin(FVector::UpVector, ...)` und `Hand.BaseQuat * Spin` für eine Drehung um die Welt-Z-Achse. Das stimmt nicht.

- Datei: `game/Source/Outpost/OutpostEvents.cpp`, Zeilen 804–805
- Vorgabe: `einbau.md` Punkt 6, lokale Z-Achse. In `bastion/szene.json` steht `"localAxis": "Z"`. Die Minute sitzt mit `yaw -90`, `pitch 30`, `roll 90`.
- In `bastion.py` setzt die Uhr die Zeiger um die lokale Z-Achse auf 04:10.
- Unreal multipliziert Quaternionen so: `A * B` wendet zuerst B an, dann A. Beleg: [Quat.h](https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Source/Runtime/Core/Public/Math/Quat.h)
- `BaseQuat * Spin` dreht deshalb zuerst um die lokale Z-Achse des Zeigers und richtet ihn danach aus. Dieselbe Schreibweise nutzen die Hofringe in `OutpostScene.cpp`.

## Vermutungen

- `OutpostEvents.cpp` Zeilen 708–709: Nach dem Schub bleibt das Schild bei etwa 70 Prozent von `maxRad` stehen, weil `sin(progress * PI * 0.75)` bei 1 nicht 0 und nicht 1 ist. `raeumer.md` sagt nur, dass die Arme bis 0,208 Radiant heben. Ob die Endlage oben oder unten sein soll, steht nicht fest.
- `OutpostEvents.cpp` Zeile 858: `NavSys->Build()` baut die Navigation neu. Ein voller Neubau kann kurz ruckeln. Ob das im Spiel stört, ist nicht gemessen.
- `OutpostGameMode.cpp` `OnRep_WorldEvents`: Wenn der Stand ankommt, bevor `BeginPlay` lief, wird nicht synchronisiert. `InitializeEvents` liest danach den GameState. Das sollte für später Verbundene reichen, ist aber nicht im laufenden Spiel geprüft.
- `uhrfeder` nach Aufnahme ausblenden steht in der Vorgabe, in `OutpostEvents.*` fehlt der Schalter. Kann an anderer Stelle sitzen.
- Kompilieren: Die benutzten Engine-Funktionen gibt es in 5.9.0-release, darunter `GetServerWorldTimeSeconds`, `FAutoConsoleCommandWithWorldAndArgs`, `SetCollisionEnabled`, `Build`. Ob der ganze Commit baut, ist hier nicht gelaufen.

## Was zur Vorgabe passt

- Startzeiten liegen im GameState und gehen an Clients und später Verbundene.
- Gemeinsame Serverzeit kommt von `AGameStateBase::GetServerWorldTimeSeconds`. Beleg: [GameStateBase.h](https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Source/Runtime/Engine/Classes/GameFramework/GameStateBase.h)
- Luke: 39 Schlüssel, Interpolation, Kollision erst am Ende.
- A1-Grube bleibt, Stamm und Krone folgen `a1PushCm`.
- Ketten und Zettel ohne eigene Extra-Kollision in der Bewegung, Dedicated Server lässt Schmuckteile weg.
- Bodenbruch blendet `bodenplatte_porter` aus, schaltet Kollision ab, zeigt `bruch`. Spät Verbundene sehen den Endzustand.
- Uhrzeiger drehen um die lokale Z-Achse.

## Nicht gefunden

Kein klarer Compile-Fehler in den gelesenen Dateien. Kein fehlender Replikations-Eintrag für `WorldEvents`.
