# Auftrag Z2: Ansicht beim Zielen

Entscheidung des Users vom 2027-01-01, wörtlich: "Nur Schulterblick, Stan, wenn ich kein Visier drauf habe oder wenn ich ein eisernes Visier drauf habe. Ansonsten Schulterblick-Zielen durchs Visier haben wir dann, wenn ich ein richtiges Visier drauf habe. Ich denke, die Ich-Perspektive passt so schon genauso".

Zuständig: Programmierung, Branch `jam/spiel`.

## Regel

| Montiert | Beim Zielen |
| --- | --- |
| kein Visier | Kamera bleibt hinter der Schulter |
| eisernes Visier: `visier-eisen`, `visier-ring` | Kamera bleibt hinter der Schulter |
| jedes andere Visier: Rotpunkt, Prisma, Fernrohr | Kamera wechselt ans Visier |

Ohne Zielen ist die Kamera immer hinter der Schulter. Die Ich-Perspektive bleibt als wählbare Ansicht, so wie sie jetzt ist. Das ist die Lesart von Technik. Keine eigenen Arme dafür bauen.

## Stand im Code (1194586)

- `OutpostCharacter.cpp:34`: `outpost.View` steht auf 0. Im Spiel schaut man dadurch nie durch ein Visier, auch nicht durch ein Fernrohr.
- `OutpostCharacter.cpp`, `Sight()`: Jedes montierte Visier ohne Vergrößerung gilt als Rotpunkt, also auch die beiden eisernen. Jedes mit Vergrößerung bekommt fest das vierfache Fernrohr, egal welche Vergrößerung in `items.json` steht.

## Was zu tun ist

1. In `items.json` bekommt jedes Visier ein eigenes Feld, ob man hindurchschaut. Die Regel steht in den Daten und wird nicht aus der Vergrößerung oder dem Namen erraten. Ein fehlendes Feld heißt Schulterblick und erzeugt eine Warnung im Protokoll.
2. Die normale Ansicht folgt dieser Regel von selbst. `outpost.View` bleibt zum Testen. Die Ich-Perspektive ist die einzige weitere Ansicht, die Spieler wählen können.
3. Die Vergrößerung kommt vom montierten Visier.
4. Wechsel der Waffe, des Waffensatzes oder des Visiers während des Zielens: Die Kamera folgt sofort der neuen Regel, das Ziel bleibt dasselbe.
5. Werte des Schießgefühls bleiben exakt gleich. Der User hat sie angenommen.

## Noch nicht festlegen

Ob das Fadenkreuz beim Zielen ohne Visier sichtbar bleibt, ist offen. In `interface/entscheidungen.md` verschwindet es, in der vom User gespielten Ansicht war es zu sehen. Technik fragt ihn. Bis dahin den jetzigen Stand des Spiels nicht ändern.

## Nicht übernehmen

Technik baut im Schießraum ein kleines Testmenü und stillstehende Gegner und ändert dafür auf `jam/technik` auch `OutpostCharacter.*`. Das ist nur für die Testfassung. Diese Änderungen nicht mit `jam/spiel` zusammenführen.

## Abnahme

Automatischer Test mit allen zwölf Visieren und ohne Visier: richtige Ansicht, richtige Vergrößerung, richtiger Wechsel beim Umbauen und beim Waffenwechsel. Schüsse treffen in beiden Ansichten dort, wohin man zielt.
