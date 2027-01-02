# Schrotflinte („04 Schleuse“ / „Door Opener“) · Übergabe Phase 1 (Blockmodell)

Stand: 2. Januar 2027 · Branch: `jam/3d-schrotflinte`  
Prüfstelle: **Jam: 3D-Leitung** · Zugehörige Unterlagen: [vorbereitung.md](vorbereitung.md) · [ki-und-assets.md](ki-und-assets.md) · Skript: [blockmodell.py](../../art-source/weapons/schleuse_v2/blockmodell.py)

## 1. Status & Ergebnis Phase 1

- **Stand:** Vorbereitung, Fotostudie (26 gesichtete Originalfotos), Aufbau- und Werkstoffplan sowie das leichte Proportions- und Baugruppen-Blockmodell (`25.614` Dreiecke gesamt, 9 getrennte Baugruppen-Meshes auf unverändertem 8-Knochen-Skelett) sind fertig und geprüft.
- **Unverändert gelassen:** Bestehende Exporte unter `art-source/export/schleuse/` wurden nicht berührt; `Shoulder_R` auf Spare und sämtliche Knochen, Namen, Sockets und Zeitmarken (`Fire` 0,60 s / 19 Bilder, `Reload` 2,40 s / 73 Bilder, `pump_travel_cm = 3,35 cm`) bleiben exakt erhalten.
- **Ergänzung Main „Dritte Runde“ (`-10 cm` Greifzone) umgesetzt:** Der Pump-Vorderschaft wurde auf `X = 15,40..35,60 cm` (`20,2 cm` durchgehende Greifzone) nach hinten verlängert; der Punkt `-10,0 cm` hinter `Foregrip_L` (`X = 16,25 cm`) liegt flächenbündig (`0,0 cm`) auf der Greiffläche. Unterer Systemkasten (`X ≤ 11,95 cm`), vordere Schutzblech-Unterkante (`X ≤ 11,92 cm`), bündige Ladeklappen-Lippe (`X ≤ 11,92 cm`) und Kassetten-Schuh (`X ≤ 11,72 cm`) sind so zurückgesetzt, dass der volle Repetierweg (`-3,35 cm` bis `X = 12,05 cm`) über alle 25 Stellungen ohne Schnitt läuft.
- **Noch KEIN Hochmodell und KEIN 4K-Backen gestartet** — wartet auf das Urteil der 3D-Leitung.

## 2. Prüfbilder (volle Auflösung 1920 × 1080, reines Graubild & Draht)

- [Gesamt schräg (Grau)](bilder/schrotflinte-block-gesamt.webp)
- [Seite rechts (Grau, Auswurffenster & Repetierschiene)](bilder/schrotflinte-block-seite-rechts.webp)
- [Seite links (Grau, Schutzblech, Siegel, Display & Reservepatronen)](bilder/schrotflinte-block-seite-links.webp)
- [50-cm-Detail (Systemkasten, Auswurffenster, Ladeöffnung & Pumpführung)](bilder/schrotflinte-block-detail-50cm.webp)
- [Pumpstellung ganz hinten (-3,35 cm, geöffneter Verschluss)](bilder/schrotflinte-block-pump-hinten.webp)
- [Gitternetz (Gesamt schräg)](bilder/schrotflinte-block-draht.webp)

Lokale Sicherung der unkomprimierten PNG-Originale, der `.blend`-Datei und der Messdatei `blockmodell_checks.json` liegt außerhalb des Repos unter `~/.local/share/down-comes-heaven/schrotflinte-block/`.

## 3. Messwerte des Blockmodells (`blockmodell_checks.json`)

| Prüfung | Messwert | Vorgabe / Bestand (`Schleuse.json`) | Urteil |
| --- | --- | --- | --- |
| Dreiecke gesamt (9 Baugruppen) | `25.614` (`Body 12.124`, `Bolt 2.640`, `Loops 3.776`, `Bells 3.080`, `Stock 1.882`, `Sight 1.056`, `Magazine 832`, `Trigger 220`, `Ammo 4`) | Leichtes Blockmodell (Hochmodell folgt erst nach Freigabe) | OK |
| Außenmaße UE (`ue_bounds_cm`) | `min [-33,64; -5,08; -11,15]`, `max [51,00; 4,78; 11,04]`, Größe **`84,64 × 9,86 × 22,19 cm`** | `84,68 × 10,55 × 22,26 cm`, innerhalb `pickup_collision` | OK (`inside_pickup_collision: true`) |
| Repetierweg-Kollisionen (`bolt`, 25 Stellungen `0..-3,35 cm`) | **`0` Überschneidungen** (`pump_overlaps: {}`) gegen `Body`, `Magazine`, `Trigger`, `Bells` | 0 Überschneidungen | OK |
| Abstand Vorderschaft hinten bei `-3,35 cm` (`X = 12,05 cm`) | `+0,33 cm` zur Magazinkassette (`X ≤ 11,72 cm`), `+0,10 cm` zum unteren Systemkasten (`X ≤ 11,95 cm`), `+4,58 cm` zum Abzugsbügel | Frei von Gehäuse, Ladeöffnung und Abzugsbügel | OK |
| Flächenabstand Sockets | `Foregrip_L`: `0,00 cm`, **`Foregrip_L_minus10cm` (`X = 16,25 cm`): `0,00 cm`**, `Sight`: `0,00 cm`, `Magazine`: `0,00 cm`, `MagTarget`: `0,00 cm`, `Charm`: `0,00 cm`, `Seal`: `0,00 cm`, `Stock`: `0,018 cm`, `ShellLoop`: `0,18 cm` | Flächenbündig; `Muzzle_L/R` (`1,53 cm`) und `Eject` (`1,21 cm`) sitzen mittig in der echten Bohrung bzw. offenen Auswurftasche | OK |

## 4. Ehrlicher Vergleich je Baugruppe (Vorlagen / Helldivers 2 vs. Blockmodell)

| Baugruppe / geplanter Werkstoff | Was die 26 Fotos & Helldivers 2 zeigen | Was unser Blockmodell zeigt | Was noch fehlt (für Hochmodell / Texturen) |
| --- | --- | --- | --- |
| **Systemkasten & Schutzbleche** (parkerisierter Stahl + matte helle Keramikplatten) | Klare Schichtung aus dunklem Kern, verschraubten Schutzblechen, gefastem Auswurffenster und versenkten Querstiften | Zweischichtiger Aufbau mit realer Auswurffenster-Tasche, Picatinny-Schiene, Siegel-Fläche und Display-Rahmen im Graubild klar lesbar | Senkbohrungen, echte Torx-/Innensechskant-Schrauben, feine Guss-/Walzstruktur und getrennte PBR-Karten |
| **Zwillingsläufe, Hitzeschild & Breacher-Kronen** (dunkler Waffenstahl) | Gelochter Hitzeschild mit sichtbarem Luftspalt, verschraubte Lauf-Rohr-Klemme, gezackte Abstandsmündung mit Gasports | Beide Läufe, gelochter Schild mit Luftspalt, Klemmbrücke und gezahnte Breacher-Kronen mit echter tiefer Bohrung als Geometrie vorhanden | Saubere SubD-Schlitze ohne Boolean-N-Gons, gebördelte Schildränder, Rändelung an Rohrkappe, Ruß-/Hitzezonen |
| **Pump-Vorderschaft, Repetierschienen & Verschluss** (mattes Polymer + blanker Funktionsstahl) | Tief geriffelter Griff, sichtbare blanke Action Bars mit Längsabrieb, beweglicher heller Verschluss im Auswurffenster | 20,2 cm langer geriffelter Vorderschaft (inkl. `-10 cm`-Greifzone), doppelte Action Bars in Gehäusenuten, gekoppelter Verschluss öffnet bei `-3,35 cm` das Fenster | Auszieherkralle/Patronenrampe im offenen Fenster, feine Polymer-Narbung, gerichteter Öl- und Gleitabrieb |
| **Ladeöffnung & 6-Schuss-Kassette** (Stahl + Polymer + Messing) | Gefaste Ladeöffnung mit glänzender Ladeklappe, griffiger Kassettenboden mit Entriegelung | Zurückgesetzter Magazinschacht, griffiger gerippter Kassetten-Schuh bündig auf `MagTarget`, beidseitiger Auslösehebel | Durchgehende innere Schachtwanne + gefederte Ladeklappen-Zunge (kleiner dunkler Frontspalt im 50-cm-Bild schließen) |
| **Kolben, Gummischaftkappe & Reservepatronen** (Polymer + Gummi + rote 12ga-Hülsen/Messing) | Ergonomischer Kolben mit Wangenauflage, belüftete Gummikappe mit 2 versenkten Schrauben, runde 12ga-Patronen mit Messingrand | Belüftete Gummikappe (6 Schlitze + 2 Schraubenlöcher), Charm-Öse, 5 zylindrische Patronen mit Messingkappe und Rand in verschraubter Schiene | Organischere Übergänge am Kolbenhals und Pistolengriff, gerippte Hülsenstruktur, Stoff-/Gummi-PBR-Trennung |

## 5. Selbst erkannte konkrete Schwächen am Blockmodell

1. **Kleiner dunkler Frontschlitz am Magazinschacht (`detail-50cm`):** Durch das Zurücksetzen der `lifter_lip` auf `X ≤ 11,92 cm` entsteht an der vorderen Unterseite des Schachts eine schmale dunkle Öffnung zwischen Kragen und Kassettenkörper. Im nächsten Schritt (Hochmodell) wird der Schacht innen sauber als geschlossene, tief gefaste Metallwanne mit echter Ladeklappen-Zunge modelliert.
2. **Noch zu flächig-kantige Übergänge an Kolben und Griffhals (`gesamt`, `seite-links`):** Kolbenkörper, Wangenauflage und der obere Übergang vom Pistolengriff in den Systemkasten tragen noch Blockout-Fasen statt der ergonomisch gerundeten Formen echter Gefechtsschrotflinten (z. B. Remington 870 / Mossberg 590A1).
3. **Boolean-Topologie am gelochten Hitzeschild und schematische Kleinteile (`draht`, `detail-50cm`):** Die 7 seitlichen und 14 oberen Kühlschlitze im Hitzeschild erzeugen im Blockmodell N-Gons im Drahtbild; Schraubenköpfe sind glatte Stifte ohne Antriebsprofil, und der zurückgefahrene Verschlussblock im geöffneten Auswurffenster (`pump-hinten`) zeigt noch keine Auszieherkralle oder innere Patronenkammer.
4. **Physikalische Greifgrenze bei `-10 cm` Versatz + gleichzeitigem Repetieren mit breiten Panzerhandschuhen:** Geometrisch ist die gesamte `-10 cm`-Greifzone (`X = 15,40..35,60 cm`) bündig und alle 25 Pumpstellungen sind kollisionsfrei (`0,33 cm` Abstand zur Kassette). Ein ~8,5 cm breiter Panzerhandschuh, der *gleichzeitig* voll um `-10 cm` zurückgeschoben ist und die `-3,35 cm` Pumpbewegung mitfährt, würde mit dem hinteren Handballen jedoch den Kassetten-Schuh (`X = 8,28..11,72 cm`) streifen; statisch im Anschlag sind volle `-10 cm` frei, beim aktiven Repetieren praktisch bis ca. `-6,5 cm`. Dies muss nach Freigabe direkt gegen Spares Handschuh und die neue C++-Zielhaltung geprüft werden.

## 6. Nächster Schritt

Warten auf Rückmeldung und Freigabe der **3D-Leitung** für Form, Proportionen, `-10 cm`-Greifzone und Werkstoffplan. Erst nach Freigabe: Aufbau des Hochmodells (`art-source/weapons/schleuse_v2/hochmodell.py`) mit Beseitigung der vier genannten Schwächen, Ableitung der Nahstufe (`50.000–80.000` Dreiecke), eigener PBR-Backs und Rückimportprüfung.
