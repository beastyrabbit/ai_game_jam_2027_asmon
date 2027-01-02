# 3D-Leitung · 2. Januar 2027

Die Leitung prüft vor der Vorlage. Über das Aussehen entscheidet der User am Muster. Keine Serie vor seinem Ja. Ältere Spieldateien bleiben bis dahin technische Platzhalter. [Prüfkriterien und Kosten](../technik/qualitaet-modelle.md) · [Figurenentscheidungen](../concept-art-figuren/entscheidungen.md) · [Arbeitsweise](../arbeitsweise-main-thread.md)

[Haut](wissen/haut.md) · [Stoff](wissen/stoff.md) · [Chitin](wissen/chitin.md) · [Metall](wissen/metall.md) · [Vegetation](wissen/vegetation.md) · [Backen](wissen/backen.md) · [Detailkarten](wissen/detailkarten.md)

## Laufende Arbeiten

Die Ordner liegen jeweils unter `_bmad-output/` auf dem angegebenen Branch. Die Zitate sind wörtliche Ausschnitte. Sie gelten jeweils nur für den bezeichneten Stand.

| Thread und Übergabe | Thema und Stand | Letztes Urteil des Users | Nächster Schritt |
| --- | --- | --- | --- |
| Jam: 3D-Modelle · `jam/modelle` · `modelle/uebergabe.md` · Gemini Neon | Tender Ovid, Haltepunkt `1dee984` (Zwischenstand, keine Freigabe), läuft jetzt auf Gemini Neon weiter. CC0-Vorlage lädt nun alle 3 Feinmodellierungsstufen (677k statt 169k Punkte, Ohrknorpel/Lider/Sehnen/Nägel da, Kiefer korrigiert). Offen: Augenmaterial (fast schwarz), glatte/teils rote Haut, Haar über Ohr, holziges Leder am Reif, Griff-/Druckprobe, Fotovergleich. | „Die Haut sieht irgendwie nicht gut aus“ und „Auch der Hut passt irgendwie nicht richtig an den Kopf ran.“ Danach „Wir wollen richtig geile Charaktere haben. Wir wollen richtig geilen Stoff haben und wir wollen richtig geile Haut haben“ | Neue Bilder nach Behebung von Augen/Haut/Haar/Leder und Griffprobe streng prüfen (mind. 3 Schwächen nennen). Danach dem User Porträt, Profil, Hand, Ganzfigur und Griff-Film zeigen. |
| Jam: 3D-Gegner · `jam/gegner-3d` · `gegner-3d/uebergabe.md` · Gemini Neon | Läuferkopf ab Haltepunkt `06d` (`cd3f076d`, halbe Auflösung) auf Gemini Neon weiterlaufend. Spielnetz 0 Kontakte, Hochmodell 7 an Schnabelspitze, Zahnabstand >= 4,12 mm. Offen: Stirn vorn zu glatt, Panzer teils holzig, Hauer-Rand/Spitze, Braue ungemessen, volle Auflösung/UV/Backen/FBX. | Zu 03 „wir sind so bei vielleicht 60% von dem, was ich nachher als reales Modell brauche.“ und „diese tiefen Risse zum Beispiel müssen im Modell drin sein“ | Volle Auflösung + Bilder streng prüfen (mind. 3 Schwächen nennen). Nach bestandener Form Bildpaar Fall 1 gegen Fall 3. Keine Varianten mit eigenen Karten. |
| Jam: 3D-Pflanzen · `jam/pflanzen` · `pflanzen/uebergabe.md` · Gemini Neon | Nordzufahrt 04, lokal. Fernbilder tragen, Nahbilder nicht bestanden. | Nur zum Straßenrand 04 „Okay ich glaube, das ist für den Moment in Ordnung.“ | Probe mit einer Großblattpflanze und einem Baumansatz prüfen, danach die übrigen fünf Punkte. |
| Jam: 3D-Welt · `jam/welt` · `welt-modelle/uebergabe.md` · Gemini Neon | Werkstatt und Schrein 03, `97ea5243`. Schraubstock und Tuch besser, Bodenriss schlechter als 02. Nicht bestanden. | Zum früheren Weltstand „sieht besser aus erinnerdich aber daran wir sind millität und wann und wo und wie unser unsiversum ist“ | Probe einer Bruchwand von 1 × 1 m prüfen, danach Putz, Werkzeug, Wachs, Kleinteile und Gebrauchsspuren. |
| Jam: Drohnen · `jam/drohnen` · `drohnen/uebergabe.md` · Gemini Neon | Ruht und bleibt für die zweite Auswahl `b68663a` offen. Übergabe `ec64daf0` gelesen, alle 26 Verweise geprüft. Sechs technische Vorlagen und 13 Fernformen, 15.778.260 Byte FBX ohne Waffe und gemeinsame Texturen. | „ja“ zur Richtung ohne Propeller | Vor nächstem Modell Auswahl und Fotostudie. Watchbill mit Patience nur schwebend nachladen, der Kasten ragt beim Wechsel am Boden 14,14 cm nach unten ins Gelände. |
| Jam: 3D · Spare · 01 Mittel · `jam/3d-spare-01` · `3d-spare-01/uebergabe.md` · Gemini Neon | Läuft (Phase 1): Bestand sichern, >= 20 fehlende Echtfotos für starre Schulter-/Knie-/Schienbeinschalen + Kragen/Sohlen, Aufbauplan für Seite/Rücken/Draufsicht inkl. realistischer Schaftauflage in der Schultertasche zwischen Brustplatte und Schulter (Hinweis `db652b6`), leichtes Blockmodell (`Helmet`, `Chest`, `Legs`, `Boots`). Keine Haut/Kopf/Hände (Ovid), kein Eingriff in `Shoulder_R`/Exporte. | Kein neues Urteil zur Passprobe. 01 Mittel ist die festgelegte Startausrüstung. | Fotostudie, Aufbauplan (inkl. Schultertasche) und Grau-/Drahtbilder des Blockmodells streng prüfen (mind. 3 Schwächen nennen). |
| Jam: 3D · Sturmgewehr · `jam/3d-sturmgewehr` · `3d-sturmgewehr/uebergabe.md` · Gemini Neon | Messung `bd88bc1b` angenommen. Läuft an Fingerwinkeln der rechten Hand (neben/am Abzug). Folgeauftrag eingereiht: nach `db652b6` sitzt `Shoulder_R` bei Y=26 cm zu weit außen; echte Anschlagfotos mit Schutzweste prüfen und neuen Punkt in der Schultertasche zwischen Brustplatte und Schulter suchen (Richtwert `(6 / 10 / 164)` cm) bzw. Auflage für neues Spare-01-Blockmodell beschreiben. | Keins | Erst Fingerhaltung am Bild prüfen, dann neuen Schultertaschen-Punkt prüfen. Nachmessung mit `zielhaltung-referenz.json` und neue Größentabelle erst danach. Hochmodell erst nach Ovid und Läufer. |
| Jam: 3D · Patience · `jam/3d-patience` · `3d-patience/uebergabe.md` · Gemini Neon | Gestartet (Phase 1): >= 20 Echtfotos (schwere MGs, Kasten, Gurt, Goldnaht, Siegel), Maße/Aufbauplan inkl. aller 8 Knochen, Zeitmarken und Watchbill-Schuh, leichtes Blockmodell. Keine Exportänderung. | Relikt vom Titelbild als Vorlage bestätigt. | Fotostudie, Aufbauplan und Grau-/Drahtbilder des Blockmodells streng prüfen (mind. 3 Schwächen nennen). |
| Jam: 3D · Schrotflinte · `jam/3d-schrotflinte` · `3d-schrotflinte/uebergabe.md` · Gemini Neon | Gestartet (Phase 1): >= 20 Echtfotos (taktische Pump-Schrotflinten, Hitzeschild, Führung, Ladeklappe), Maße/Aufbauplan auf Basis `Schleuse.json` (6 Schuss, bewegter Vorderschaft), leichtes Blockmodell. Keine Exportänderung. | Keins | Fotostudie, Aufbauplan und Grau-/Drahtbilder des Blockmodells inkl. Repetierweg streng prüfen (mind. 3 Schwächen nennen). |
| Jam: 3D · Spucker · `jam/3d-spucker` · `3d-spucker/uebergabe.md` · Gemini Neon | Gestartet (Phase 1): >= 20 Echtfotos (schwere Käfer, Kalksteinrisse, Moos, Kehlsack), Anatomie-/Budgetplan (Fall 3, keine Varianten-Kartensätze, gemeinsame Detailkarten, volle Auflösung für Kopf/Maul/Kehlsack), leichtes Blockmodell auf Basis `a4/vorlage.webp` und `Beetle_Spitter.json`. | A4 im Kern bestätigt, tiefer Körper mit Kehlsack und Hornmündung. | Fotostudie, Anatomieplan und Grau-/Drahtbilder des Blockmodells streng prüfen (mind. 3 Schwächen nennen). |
| Jam: 3D · Drohnen-Muster · `jam/3d-drohnen-muster` · `3d-drohnen-muster/uebergabe.md` · Gemini Neon | Gestartet (Phase 1): >= 20 Echtfotos (Militär-UAVs, Vektordüsen, Optik, Kufen, Verschleiß), Aufbauplan (bei Mote und Watchbill Anschlüsse/Drehpunkte wie in `baukasten.md`) und leichte Blockmodelle **nur für die sechs bestätigten Drohnen** (D01 Mote, D02 Telltale, D07 Sextant, D12 Watchbill als Muster, D15 Towline, D10 Skim). Zweite Gruppe inkl. Gleaner bleibt gesperrt. | „1,2,4,6,9,10“ und „ja“ zur Richtung ohne Propeller | Fotostudie, Aufbauplan (inkl. `baukasten.md`-Namen für Mote/Watchbill) und Blockmodell-Ansichten streng prüfen (mind. 3 Schwächen nennen). |

## Modellwechsel · 2. Januar

Neue Vorgabe des Users über Main: **Erst einmal nur Gemini Neon, und davon so viel wie möglich**, damit das Limit genutzt wird. Astra und Opus bleiben aus. Auch die 3D-Leitung, `3D-Gegner` (ab `cd3f076d`) und `3D-Modelle` (ab `1dee984`) laufen jetzt alle auf Gemini Neon High.

**Verschärfte Prüfung (Neon prüft Neon):**
- Bei jeder Abnahme jedes Bild einzeln öffnen, gegen echte Fotos und Helldivers 2 halten und **mindestens drei konkrete Schwächen** nennen, bevor etwas durchgeht. Main sieht sich jede Abnahme zusätzlich an.
- Besteht ein Modell auch nach einer Korrekturrunde nicht, nicht endlos nachbessern, sondern mit Bildern an Main melden.
- **Reihenfolge an der Render-Sperre:** (1) Läuferkopf, (2) Bruchwand und Pflanze mit Baum, (3) Blockmodelle (nur sehr kurze Grau-/Draht-Vorschauen, nie den Läuferkopf aufhalten). Jeder Blender-Lauf läuft über `flock /tmp/jam-blender-render.lock` (`nice -n 19`, `ionice -c 3`, max. 6–8 Threads).
- **Noch kein Hochmodell** aus den Vorbereitungsthreads starten, bevor Aufbauplan und Blockmodell abgenommen sind.
- **Drohnen-Anschlüsse:** Bei Mote und Watchbill alle Anschlüsse und Drehpunkte im Aufbauplan wie in `baukasten.md` benennen (Code-Thread baut Mote, Gleaner, Watchbill; Gleaner wartet weiter auf das Ja des Users).

Rechnungen: [Sparliste Welt](sparliste-welt.md) · [Gegner in drei Fällen](gegnergroesse.md) · [Schulterpunkte](schulterpunkte.md)

## Entscheidungen von Main · 2. Januar

- **Welt:** Gerechnet wird mit 114,53 MB, der Schrein zählt nur einmal. Die Posten 2 bis 6 der Sparliste erst nach Packmessung und Bildvergleich umsetzen.
- **Boden und Wand:** eigene Bruchwand mit gebackenen Details statt mehr Dreiecken.
- **Gegner:** Fall 3 mit vollen Köpfen vorbereiten. Nach bestandener Kopfform an 3D-Gegner weitergeben. Die Karten der Bosse bleiben bis zur Entscheidung von Main bei 4096.
- **Neon:** Besteht eine der beiden Proben, Pflanze mit Baumansatz oder Bruchwand, auch nach einer Korrekturrunde nicht, Main melden. Main stellt den Thread dann auf Opus um.
- **Zielhaltung:** C++-Code-Thread hat gerechnet (`db652b6` auf `jam/zielhaltung`). **`Shoulder_R` bei Y = 26 cm sitzt zu weit außen auf der Schulterplatte** (16,5 cm Augenversatz beim Sturmgewehr, 19,6 cm bei Patience; Höhe und Hände stimmen). Gewehr gehört in die Schultertasche zwischen Brustplatte und Schulter (Richtwert `(6 / 10 / 164)` cm -> 1,2 cm Versatz). Nach den Fingerwinkeln sucht `3D · Sturmgewehr` nach echten Fotos einen satten Auflagepunkt an A01 (gegen den Augenbereich aus `technik/uebergabe-zielhaltung.md`) oder beschreibt die nötige Auflage für das neue `Spare 01 Mittel`-Blockmodell, ohne das alte A01 zu ändern. Nachmessung mit `zielhaltung-referenz.json` und neue Größentabelle erst danach. Kein Eilauftrag.
- **Läuferkopf und Ovid:** Sobald einer besteht, sofort an Main melden.

## Prüfprotokoll · 2. Januar

**Nordzufahrt 04 zurückgegeben.** Elf Originale geprüft. Blattadern der Großblattpflanze laufen im Zickzack, Blattspitzen sind flach gefaltet. Äste und Stützwurzeln stecken als glatte Rohre mit Schnittlinie im Stamm. Baumpilze sehen wie Bretter aus. Kannenkragen gezackt, Texturnaht vorn. Laub in den Boden gemalt. Beton wirkt wie Holz. Knittermuster im Himmel. Verlauf, Blickachse, Staffelung, Licht und Rinde der Brettwurzel bleiben.

**Werkstatt 03 zurückgegeben.** Neun der Ansichten geprüft, Putz und Boden direkt gegen 02. Bruchwände klotzig, Putz mit Sägezähnen, Klingen aufgesteckt, Wachs wie Sandstein, kleine Rundteile eckig, zu wenig Gebrauch nach elf Jahren.

Beide Urteile beruhen auf den Bildern und den früher gesammelten Fotobeobachtungen. Ein neuer direkter Vergleich neben Fotos und Helldivers 2 steht für die nächste Fassung aus.

### Früherer Stand, vor dem Modellwechsel

Alle fünf bisherigen Threads haben den Rückkanal und den Auftrag zur Übergabe erhalten. Die Übergaben für Läufer, Nordzufahrt und Werkstatt liegen als Entwürfe vor. Der zweite Werkstattbericht ist inzwischen verlinkt. Die Originalbilder für die Abnahme von Werkstatt und Läufer stehen noch aus. Die Drohnenübergabe ist vollständig genug, um die Vorbereitung später ohne Chat fortzusetzen.

**Nordzufahrt 02 zurückgegeben.** Die drei Originale Tor, Rueck und Kronen mit je 1600 × 960 Pixeln zeigen in der Rückansicht eine im Himmel endende Straße und helle Lücken bis zum Boden. Viele Stämme tragen orange Pilzbänder auf gleicher Höhe. Die Astansätze wirken aufgesetzt, die Blattbüschel zu gleichförmig. Auf der Anfahrt sind Fugen und Markierungen fast unversehrt. Den Geländeanschluss zeigen, Pilzgruppen nach Standort verteilen, den mittleren Bewuchs staffeln und den Beton in beiden Fahrtrichtungen bei Tageslicht prüfen. Fahrraum und Truckroute beibehalten. Weitere Ansichten fehlen. Die geneigte Straße erlaubt keine Aussage zum Wasser. [Beobachtungen und Quellen](wissen/vegetation.md)

## Wechsel und Prüfung

- Bestehende Arbeiten an Ovid und Läufer haben Vorrang. Nach der Vorbereitung von Spare bei freier Kapazität Sturmgewehr und Patience jeweils einzeln vorbereiten. Keine Doppelarbeit an Ovid. Danach übrige Gegner je Art, Bosse, Trupp, nahe Welt und Drohnen.
- Vor einem Wechsel die Übergabe ohne Chat prüfen. Sie muss Ziel, wörtliche Urteile, verworfene Wege, Datenstand, Quellen, Sicherungen, Maße, Skripte, Prüfschritte, offene Mängel und nächsten Schritt erklären. Interne Links und Speicherorte bleiben außerhalb des öffentlichen Repos. Gespräch mit dem User offen lassen. Erledigte Threads ablegen, nie löschen.
- Je Thema mindestens 20 echte Fotos nur ansehen. Bei Unsicherheit Anleitung durcharbeiten und Anwendung festhalten. Hochmodell zuerst. Eigene Form und Werkstoffe neben Fotos und einem aktuellen Spiel wie Helldivers 2 prüfen. Keine Übernahme von Spielinhalten.
- Abgabe in voller Auflösung mit Gesamtbild, 2 m, 50 cm, Grau ohne Reliefkarten, Drahtbild und nötigen Bewegungsproben. Je Teil Vorbild, Modell und Restmangel benennen. Rückimport, UVs, Materialplätze, Kartenbelegung in JSON und unveränderte Skelette, Namen und Zeitmarken prüfen.
- Urteil, Probleme und fertige Modelle an Main melden. Bei Lieferung Commit, Importpfad, Größe mit Messverfahren und Hinweise für die Programmierung nennen. Nach jeder Änderung hier und in der betroffenen Übergabe nachführen.

## Platz und Betrieb

Die [Jam-FAQ](https://joinaigamejam.com/#/faq) nennt für das ZIP insgesamt 512 MiB (am 2. Januar geprüft). Vorläufige Anteile in **gepackten MB** nach Bereich. Wald, Boden und Straßen 120, Räume und Nest 90, Gegner und Bosse 100, Figuren und Waffen 80, Drohnen 10. Die ältere Waldprobe mit 116,14 MB, der neue Versuch für sechs Arten mit 110,56 MB und die 71,94 MB für Figuren mit Waffen sind Schätzungen mit unterschiedlichen Annahmen. Die tatsächliche Größe im gepackten Spiel ist offen. Bei Platzmangel zuerst Varianten reduzieren.

Höchstens vier parallele 3D-Arbeiten am Hauptstandort und eine am zweiten. Schwere Blender-Läufe nacheinander. Nur importierbare Modellfassungen ins Repo, Hochmodelle lokal sichern. Vor jedem autorisierten Push sämtliche ausgehenden Commits und Inhalte mit Gitleaks und auf private Angaben prüfen. Über 100 MB zuerst mit Main klären.
