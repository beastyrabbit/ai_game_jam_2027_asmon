# Schrotflinte („04 Schleuse“ / „Door Opener“) · KI-Werkzeuge und Quellen

Stand: 2. Januar 2027 · Branch: `jam/3d-schrotflinte` · Zugehörige Berichte: [vorbereitung.md](vorbereitung.md) · [uebergabe.md](uebergabe.md)

## KI-Werkzeuge und Nutzung (Phase 1)

- **Gemini Neon (High)** (über T3 Code / Antigravity): Auswertung des technischen Bestands (`origin/jam/modelle`, `origin/jam/spiel`, `origin/jam/3d-leitung`), visuelle Auswertung von 26 realen Referenzfotos und Fachanleitungen, Erstellung der Vorbereitungs- und Werkstoffplanung, prozeduraler Aufbau des leichten Blockmodells in Python für Blender (`art-source/weapons/schleuse_v2/blockmodell.py`), automatisierte Kollisions- und Repetierweg-Messung sowie Selbstprüfung der Grau- und Drahtbilder.
- **Lokale Werkzeuge:** Blender 5.3.1 (CPU-Hintergrundlauf mit `flock`, `nice -n 19`, `ionice -c 3`, 6 Threads), Python 3 mit NumPy/Pillow für Bildkonvertierung (WebP ohne Metadaten), Git, `gitleaks`, `agent-browser` (öffentliche Sichtrecherche ohne Speichern fremder Bilder) und Memex (Abgleich vorhandener Projektnotizen).
- **Keine KI-Bilderzeugung, kein Hochmodell und kein 4K-Backen** in Phase 1.

## Fremdassets und Rechte

**Übernommene Fremdassets in Phase 1: keine.** Es wurden weder fremde 3D-Modelle, Texturen, CC0-Scans noch Fotos gespeichert, hochgeladen, nachgezeichnet oder ins Repository übernommen. Alle unten verlinkten Fotos und Anleitungen dienten ausschließlich der reinen Sichtprüfung (Proportionen, Mechanik, Materialtrennung, Abnutzung). Alle Rechte verbleiben bei den jeweiligen Urhebern auf den verlinkten Seiten.

Eigene Projekt-Vorarbeiten als rein technischer Referenzstand (unverändert gelassen): `Schleuse.json`, `checks.json`, `schleuse.py`, `arsenal.py`, `sidearms.py`, `sizes.json` auf `origin/jam/modelle` (`1dee9846`) sowie `weapons.json` und `import_manifest.json` auf `origin/jam/spiel` (`0b494ba2`).

## Fachanleitungen und Technik-Recherche (2. Januar 2027)

- **Piotr Krynski („PIraT“): A Guide to Weapon Modeling for FPP Games** ([Polycount](https://polycount.com/)) sowie **Hard-Surface Weapon Blockout & Mechanical Clearance Workflows** ([80.lv](https://80.lv/) / Blender-Blockout-Leitfäden für Pump-Action-Schrotflinten).
- **Gelerntes (angewendet im Blockmodell):**
  1. Ein Pump-Action-Blockmodell wird streng nach Hauptsilhouette und mechanischem Freiraum aufgebaut — doppelte Repetierschienen, Auswurffenster-Tasche, Handschuh-Freiraum im Abzugsbügel und der volle Rücklaufweg des Vorderschafts müssen geometrisch frei laufen, bevor irgendein Hochdetail entsteht.
  2. Jede bewegliche oder austauschbare Baugruppe bleibt im Blockmodell als sauber getrennter Baukörper mit winkelbegrenzten Fasen erhalten, sodass bereits das unbeleuchtete Graubild ohne Normalenkarte Wandstärken, Trennfugen und Kraftflüsse lesbar zeigt.

## Fotostudie · 26 einzeln gesichtete Originalfotos (2. Januar 2027)

Sämtliche Fotos wurden am 2. Januar 2027 direkt über Wikimedia Commons im Browser angesehen (keine Speicherung fremder Bilddateien). `File:Stoeger_SP312.png` wurde als Ausschnitt aus `File:Combat_Shotgun.jpg` erkannt und deshalb nicht doppelt gezählt.

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtung (Bauweise, Mechanik, Material, Abnutzung) |
| --- | --- | --- |
| 01 | [Mossberg M590 breacher shotgun](https://commons.wikimedia.org/wiki/File:Mossberg_M590_breacher_shotgun.jpg) | Gezackte Breacher-Abstandskrone mit 4 radialen Gasports dahinter; stark geriffelter matter Polymer-Vorderschaft mit Längs-Griffmulden; dunkler geölter Stahl gegen matte Picatinny-Schiene. |
| 02 | [PEO Mossberg 590A1](https://commons.wikimedia.org/wiki/File:PEO_Mossberg_590A1.jpg) | Gelochter Metall-Hitzeschild mit sichtbarem Luftspalt über dem Lauf; schwere gerändelte Magazinkappe; stumpfe schwarze Gummischaftkappe am Kolbenabschluss. |
| 03 | [Mossberg 590-cbt](https://commons.wikimedia.org/wiki/File:Mossberg_590-cbt.jpg) | Scharf geschnittenes Auswurffenster mit abgerundeten Ecken im rechten Systemkasten; blanker Verschlussblock mit feinen Längs-Schleifspuren innen sichtbar; klarer Absatz am Laufübergang. |
| 04 | [Mossberg M590A1](https://commons.wikimedia.org/wiki/File:Mossberg_M590A1.JPG) | Matt-grauer parkerisierter Lauf ohne Spiegelglanz gegenüber glatterem eloxiertem Systemkasten und rauem genarbtem Polymer; zwei versenkte Stahl-Querstifte; geschütztes Ringvisier mit Seitenwangen. |
| 05 | [Shotgun loading](https://commons.wikimedia.org/wiki/File:Shotgun_loading.jpg) | Nahaufnahme der unteren Ladeöffnung: stark gefaste Gehäusekante mit blankem Metallabrieb am Rand, spiegelnd polierte stählerne Ladeklappe (Carrier) mit Längskratzern durch Patronenkontakt. |
| 06 | [Winchester M1200 Shotgun](https://commons.wikimedia.org/wiki/File:M1200_Shotgun_(7414627784).jpg) | Heller gebürsteter Verschluss im dunklen Auswurffenster; belüftete Gummischaftkappe mit horizontalen Kompressionsschlitzen; klarer Kontrast zwischen Laufstahl und geriffeltem Vorderschaft. |
| 07 | [Mossberg 590A1 mit Hitzeschild](https://commons.wikimedia.org/wiki/File:590a1_001.jpg) | Enger vertikaler Abstand zwischen Lauf und Magazinrohr; durchgehender gelochter Hitzeschild mit vorderer Klemmschelle und aufgesetzter Visierschiene. |
| 08 | [Remington 870 P (Wehrtechnische Studiensammlung)](https://commons.wikimedia.org/wiki/File:0028228352_Remington_Model_870_P_in_Wehrtechnische_Studiensammlung.jpg) | Reale Dienstabnutzung: grauer Kantenabrieb um die Abzugsstifte am Systemkasten, blanke Längsschleifspuren auf dem Führungsrohr vor dem Vorderschaft, deutliche Trennfuge zur Gummischaftkappe. |
| 09 | [Remington 870 (Lippujuhlan päivä 2014)](https://commons.wikimedia.org/wiki/File:12_Remington_870_Lippujuhlan_p%C3%A4iv%C3%A4_2014.JPG) | Im Tageslicht wirft nur der blanke Verschluss im Auswurffenster kühle Himmelsreflexe, während der parkerisierte Systemkasten und der matte Polymerkolben ruhig und stumpf bleiben. |
| 10 | [Remington 870 Police Magnum (2013)](https://commons.wikimedia.org/wiki/File:12_Remington_870_Police_Magnum_Lippujuhlan_p%C3%A4iv%C3%A4_2013.JPG) | Schrägansicht auf dicke gerippte Gummischaftkappe mit zwei versenkten Schraubenlöchern; robuste Klemmschelle zwischen Lauf und unterem Rohr nahe der Mündung. |
| 11 | [Remington 870 mit 12-Gauge-Patronen](https://commons.wikimedia.org/wiki/File:870bad.jpg) | Echte Proportionen roter 12-Gauge-Patronen: längsgerippte matte rote Kunststoffhülse mit abgesetzter kurzer Messingkappe und Rand — Referenz für Kolbenschlaufen und Kassette. |
| 12 | [AR-15 und Remington 870 im Vergleich](https://commons.wikimedia.org/wiki/File:AR-15_and_Remington_Model_870.jpg) | Direktvergleich zum Sturmgewehr: niedriger, kompakter Systemkasten, leicht abfallende Kolbenlinie unterhalb der Laufachse, ausgewogene Bauhöhe zwischen Lauf und Vorderschaft. |
| 13 | [Akkar Churchill TS870](https://commons.wikimedia.org/wiki/File:Akkar-Churchill-TS870.jpg) | Kurze Gefechtsschrotflinte: blanke stählerne Repetierschienen blitzen im Spalt zwischen Vorderschaft und Gehäuse auf; wuchtige, gedrungene Frontproportionen. |
| 14 | [Stevens 320 12ga](https://commons.wikimedia.org/wiki/File:Stevens-320-12ga.jpg) | Pistolengriff-Schaft mit seitlichem Patronenhalter am Kolben, geschütztem Ringvisier mit Seitenwangen, hohem Korn und langem geriffeltem Polymer-Pumpgriff — direkte Parallele zu „Schleuse“. |
| 15 | [Combat Shotgun (Stoeger SP312)](https://commons.wikimedia.org/wiki/File:Combat_Shotgun.jpg) | Klare Seitenproportionen eines modernen taktischen Pistolengriff-Aufbaus: tiefe Querrillen am Pumpgriff, Picatinny-Schiene auf dem Gehäuse, massiver Abzugsbügel mit großem Fingerraum. |
| 16 | [Shotgun (Latrun Exhibition)](https://commons.wikimedia.org/wiki/File:Shotgun-latrun-exhibition-1.jpg) | Verschraubter seitlicher Patronenhalter, massive Lauf-Rohr-Klemmschelle mit Querschraube und starker öliger Abrieb entlang des unteren Stahlrohrs im Repetierbereich. |
| 17 | [Shotgun Blast (USMC)](https://commons.wikimedia.org/wiki/File:Shotgun_Blast_(7401068850).jpg) | Zweihändiger Anschlag mit gepanzerter Schulter: matte Läufe zeigen nur schmale obere Glanzkanten, keine breiten spiegelnden Flächen. |
| 18 | [Shoot House Breacher Close-up](https://commons.wikimedia.org/wiki/File:Shoot_House_160309-M-DW621-029.jpg) | Nahaufnahme einer Breacher-Schrotflinte am Türschloss: gezahnte Abstandsmündung mit Längsschlitzen, starke helle Abriebstreifen auf Rohr und Repetierschiene, gepolsterte Handschuhe in den Pumprippen. |
| 19 | [Firing M104 at simulated lock](https://commons.wikimedia.org/wiki/File:Firing_a_M104_shotgun_at_a_simulated_lock_-_170125-M-GE142-0584.jpg) | Türbrecher-Haltung mit Pistolengriff-Kolben und gestreckter Stützhand am Vorderschaft; klare Sichtbarkeit der seitlichen Baugruppentrennung zwischen Systemkasten und Rohren. |
| 20 | [Door breaching (USMC)](https://commons.wikimedia.org/wiki/File:Door_breaching.jpg) | Ballistisches Türbrechen im Einsatz: kompakter schwerer Vorderbau, Staub- und Schmauchbelastung an Mündung und Vorderschaft. |
| 21 | [Kel-Tec KSG Doppelrohr-Pump](https://commons.wikimedia.org/wiki/File:Adrian_with_the_KSG_-_8628404665.jpg) | Taktische Doppelrohr-Pump-Action: wuchtige Frontsilhouette, gekühlter oberer Mantel mit Lüftungsschlitzen, durchgehende Ober-Schiene und griffiger unterer Pumpgriff. |
| 22 | [2CR M500 Qualification (5593334)](https://commons.wikimedia.org/wiki/File:2CR_Soldiers_qualify_on_the_M500_shotgun_(5593334).jpg) | Hervorragende Abnutzungsreferenz: hellblanke Abriebspuren genau entlang der flachen Repetierschiene und der oberen Auswurffenster-Kante, kreidig-matt abgenutztes dunkles Gehäuse, matter Handschuh. |
| 23 | [SOTG Breaching (Image 1)](https://commons.wikimedia.org/wiki/File:140107-M-LS369-001_-_Special_Operations_Training_Group_prepares_2-1_Marines_for_MEU_(Image_1_of_10).jpg) | Körperproportionen und Schaftlage an der Schutzweste: Kolbenkappe liegt tief in der Schultertasche, kompakte Gesamtlänge vor dem Körper. |
| 24 | [2CR M500 Qualification (5593332)](https://commons.wikimedia.org/wiki/File:2CR_Soldiers_qualify_on_the_M500_shotgun_(5593332).jpg) | Schussmoment mit Rauch aus dem Auswurffenster, schmale helle Kantenreflexe oben auf dem Systemkasten, zurückgezogene linke Hand in der Repetierbewegung. |
| 25 | [SOTG Breaching (Image 2)](https://commons.wikimedia.org/wiki/File:140107-M-LS369-002_-_Special_Operations_Training_Group_prepares_2-1_Marines_for_MEU_(Image_2_of_10).jpg) | Seitenansicht beim Schuss auf ein Schloss: stabile parallele Lauf-Rohr-Achse und klare Rückstoßlinie in die Schulter. |
| 26 | [2CR M500 Qualification (5593341)](https://commons.wikimedia.org/wiki/File:2CR_Soldiers_qualify_on_the_M500_shotgun_(5593341).jpg) | Geöffneter Verschluss nach dem Schuss: starker Helligkeitskontrast zwischen zurückgefahrenem blankem Stahlverschluss, dunklem Gehäuse und geriffeltem schwarzem Pumpgriff. |
