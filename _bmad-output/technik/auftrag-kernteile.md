# Auftrag K1: Kernteile der Welt an die Quests anschließen

3D-Welt liefert seit dem 2027-01-01 alle Teile, die man in den Kernquests benutzt, mit ihren Zuständen. Grundlage ist die Lückenliste `_bmad-output/welt-modelle/kernliste.md` auf `jam/welt`. Anleitung: `_bmad-output/welt-modelle/kern-einbau.md`, aktueller Stand 24bbfc8, immer das neueste `core_install.py` nehmen, weitere Gruppen folgen. `service` beim Import in `kits` und `textureDirs` aufnehmen, `ringfall` und danach `props` in `kits`, `H_Mill` ist linear.

| Teil | Wer |
| --- | --- |
| Modelle, Listen, `core_install.py`, `World/core.json` mit Ereignissen | 3D-Welt |
| `core.json` lesen, Teile und zugehörige Lichter ein- und ausblenden, Drehen und Schwingen | Bau und Test in `OutpostScene`, zusammen mit W3 |
| Questschritte lösen die Ereignisse aus, Zustände speichern und wiederherstellen | Quests |
| Import, Trockenlauf, Bilder | Bau und Test |

## Regeln

- Die Namen der Ereignisse gelten wie in `core.json`: `gun_breech`, `gun_feed`, `gun_sight`, `h2b_gun_parts_install`, `h2b_gun_defend`, `h2b_clock_spring`, `h2b_speaker_north`, `h2b_speaker_south`, `h2b_speaker_shrine`, `supply_0` bis `supply_3`. Weitere kommen mit den nächsten Gruppen dazu. Der Code darf keine feste Liste haben.
- Der Server entscheidet, alle sehen denselben Zustand. Wer später dazukommt oder lädt, bekommt sofort den richtigen Zustand ohne Abspielen.
- `h8_brood_release` lässt die vier Ringstücke im Nest wegbrechen. Zustände `reset`, `release` und `after`, zwölf feste Bahnen mit je 17 Schlüsseln, keine Physik. Anleitung in `kern-einbau.md`, Abschnitt H8, Vorlage für die Rechnung in `art-source/world/ring_state.py`. Auslöser ist der Sturz der Brutmutter bei Gegner, ein Neustart des Bosses nimmt das Ereignis zurück.
- Neu unter `props`: `a2_welded`, `egg_group_0` bis `egg_group_3` und `overflight`, dazu `stores` in der Phase fertig. Ein Neustart des Bosses stellt alle vier Gelege wieder her.
- Die Reihenfolge der Reparaturen ist frei, alle sechs Reihenfolgen müssen gehen.
- Die Uhr wird oben auf dem Umgang repariert. Der Ort unten bleibt nur als Notbehelf (`fallbackCm`), bis die Leiter im gebauten Spiel geprüft ist.
- Nachschubkisten geben erst etwas her, wenn der Deckel offen ist. Der Inhalt zählt je Spieler einmal.
- Ein fehlendes Modell oder Ereignis darf keine Quest blockieren. Es gibt eine Warnung im Protokoll.
- `core.json` enthält unter `sky` zwei gerichtete Lichter für die beiden Sonnen. Einmal laden, die alte Sonne der grauen Räume dann aus. Helligkeit im Spiel abstimmen.
- Die 21 Nebelbänder stehen in `art-source/export/plants/hain/Nebel.json` auf `jam/pflanzen` und werden genau einmal geladen. 3D-Welt verweist nur darauf.

## Abnahme

Automatischer Test: jedes Ereignis einmal auslösen, speichern, laden, Zustand vergleichen. Dazu zwei Spieler, einer tritt später bei. Bilder vorher und nachher von Geschütz, Uhr, Lautsprecher und Kiste.
