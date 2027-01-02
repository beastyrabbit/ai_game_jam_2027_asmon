# Backen und Rückimport

1. Hochmodell und Nahstufe bei gleicher Pose im Graubild ohne Normalenkarte drehen. Silhouette, tiefe Risse und Untergriffe müssen in der Nahstufe bestehen bleiben. Eng benachbarte Teile wie Finger oder Platten getrennt projizieren, wenn fremde Konturen im Ergebnis auftauchen.
2. Feine Formen aus dem Hochmodell backen. Echte Messung und Näherung im Materialbericht trennen. Bei Ovid wurde die Hautdicke abgetastet, die Stoffdicke vorgegeben. Die Werkstattprobe schätzt die Dicke aus dem Höhenfeld.
3. FBX in eine leere Szene laden. Pro Stufe Materialnamen, Reihenfolge, UV-Fläche, Verzerrung, unbeabsichtigte Überlappungen und Bildzuordnung mit der Quelle vergleichen. Grundfarbe in sRGB, Datenkarten linear. Für jede Normalenkarte die Richtung aus der zugehörigen JSON lesen.

| Geprüfter Versuch | Grün für Unreal mit DirectX | Belegung |
| --- | --- | --- |
| [Ovid](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/3595bb76c7195b8fcb23520caa8a489fafe1d239/_bmad-output/modelle/ovid-standtest.md) | +Y einmal umkehren | ORM für Abschattung, Rauheit, Metall. CT für Krümmung und Dicke |
| [Läufer 03](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/af7f68960203dbfb1af2f9beb5412c1926cb4251/_bmad-output/gegner-3d/laeufer-ue.md) | +Y einmal umkehren, auch im Detail | ARCT für Abschattung, Rauheit, Krümmung, Dicke |
| [Werkstatt](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/7f156abd8a8c8d9658228e867052b2adc34be4e1/_bmad-output/welt-modelle/werkstatt.md) | Bereits DirectX | ACTR für Abschattung, Krümmung, Dicke, Rauheit |

Zur Kontrolle Streiflicht von zwei Seiten über eine bekannte Erhebung führen. Bei vertauschten Kanälen kann eine Vertiefung glänzen oder eine Naht nach innen kippen.
