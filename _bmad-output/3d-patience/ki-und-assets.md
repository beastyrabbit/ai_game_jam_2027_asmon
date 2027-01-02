# Patience · KI-Nutzung, Quellen und Assets

Stand: 2. Januar 2027 · Branch: `jam/3d-patience` · Phase 1 (abgenommen) & Phase 2 Rev 2 (Hochmodell, Spielnetz LOD0/LOD1/LOD2, 2K+512-Detailkarten & 4K-Vergleich, HDRI-Prüfbilder).

## KI-Werkzeuge (Jam-Offenlegung)

| Werkzeug | Einsatz in diesem Thread | Hinweis |
| --- | --- | --- |
| **Gemini Neon (High)** | Auswertung der Projektdokumente und technischen Grenzen (`Patience.json`, `waffenschuh.md`), Auswertung der Fotostudie und Tutorials, Erstellung von Vorbereitungs-, Aufbau- und Materialplan, Erstellung der Blender-Python-Skripte (`art-source/weapons/patience_v2/blockmodell.py`, `geometry.py`, `materials.py`, `build_phase2.py`), 2K+512-Detail- & 4K-PBR-Bake, Watchbill-LOD1/LOD2-Ableitung, Live-Passprobe gegen `SK_Spare_A01_Gloves.fbx`, FBX-Rückimportprüfung und Dokumentation | Keine fremden Fotos gespeichert, hochgeladen oder nachgezeichnet; bestehende Exporte unter `art-source/export/patience/` blieben unverändert |

### Projektinterne Vorlagen und Referenzen

- Gestalterische Hauptvorlage: `_bmad-output/concept-art-titel/relikt.webp` (siehe `_bmad-output/concept-art-figuren/entscheidungen.md`, Abschnitt „Patience und Titelbild“).
- Cult-of-the-First-Engine-Emblem für das Goldsiegel: `_bmad-output/concept-art-titel/zeichen-11.png` (Spitzbogen, schützende Hände, Flamme, Strahlenkranz) sowie gebrochene Marke `_bmad-output/concept-art-titel/dch-marke.svg`.
- Technischer Bezugsstand (nur über `git show` gelesen, nicht verändert):
  - `origin/jam/modelle:art-source/export/patience/Patience.json`
  - `origin/jam/modelle:art-source/export/spare/modules/SK_Spare_A01_Gloves.fbx`, `sizes.json`, `art-source/soldiers/portrait.py` (nur lokal zur Kollisionsprüfung an `Grip_R`, `Foregrip_L` und `Foregrip_L - 8 cm` / Maximal-Rückzug)
  - `origin/jam/modelle:_bmad-output/modelle/stand.md` (Abschnitt „Patience · H7“)
  - `jam/drohnen:_bmad-output/drohnen/waffenschuh.md` und `art-source/export/drones/Watchbill/PatienceFit.json`
  - `jam/3d-leitung:_bmad-output/3d-leitung/wissen/metall.md`, `backen.md`, `detailkarten.md`
  - `_bmad-output/technik/qualitaet-modelle.md` und `_bmad-output/spieldetails/waffen.md`

## Externe Assets und Oberflächenscans (Phase 2 – ausschließlich CC0)

Alle eingebundenen Oberflächenscans und HDRIs stammen von **Poly Haven** unter der Lizenz **CC0 1.0 Public Domain** (lokal unter `~/.local/share/down-comes-heaven/patience-v2/cc0/` abgelegt, nicht ins Repo kopiert; die gemeinsamen 512er Detailkarten `T_Detail_{Metal,Ceramic,Rubber}_512_{N,R}.png` werden direkt daraus abgeleitet und mit DirectX-`-Y`-Normalen lokal unter `~/.local/share/down-comes-heaven/patience-v2/textures/detail/` gesichert):

| Asset | Quelle (Poly Haven) | Lizenz | Einsatz in Patience Phase 2 (Rev 2) |
| --- | --- | --- | --- |
| `derelict_airfield_02` (2K HDRI) | https://polyhaven.com/a/derelict_airfield_02 | CC0 1.0 | Realistisches bedecktes Außenlicht für alle Phase-2-HDRI-Prüfbilder |
| `green_metal_rust` (Normal / Roughness) | https://polyhaven.com/a/green_metal_rust | CC0 1.0 | Gewalzte/verwitterte Stahl-Mikrostruktur, Kantenabnutzungs-Grunge & Basis für `T_Detail_Metal_512_{N,R}.png` (16-Bit-Rauheit sauber nach 8-Bit skaliert; kein Riffelblech) |
| `plaster_grey_04` (Normal / Roughness) | https://polyhaven.com/a/plaster_grey_04 | CC0 1.0 | Matte Keramik-/Verbundpanzerung, rote Panzerplatte & Basis für `T_Detail_Ceramic_512_{N,R}.png` |
| `brown_leather` (Normal / Roughness) | https://polyhaven.com/a/brown_leather | CC0 1.0 | Feinkörnige matte Gummistruktur für Pistolengriff, Vorderschaft, Schaftkappe & Basis für `T_Detail_Rubber_512_{N,R}.png` |

## Fotostudie (26 echte Fotos)

Alle 26 Fotos wurden am 2. Januar 2027 ausschließlich zur Sichtprüfung im Browser betrachtet. **Kein einziges Fremdbild wurde gespeichert, hochgeladen, in Blender geladen oder nachgezeichnet.**

### 1. Schwere Maschinengewehre & gegurtete LMGs

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 01 | [M249 FN MINIMI mit 200-Schuss-Kasten](https://commons.wikimedia.org/wiki/File:M249_FN_MINIMI_DA-SC-85-11586_c1.jpg) | Klare Dreiteilung der Silhouette (Lauf/Handschutz, Gehäuse mit untergehängtem Kasten, Skelettschaft); 7–8 sichtbare Patronen im kurzen Bogen zwischen Kastenlippe und Zuführdeckel. |
| 02 | [PEO M249 Para mit ACOG](https://commons.wikimedia.org/wiki/File:PEO_M249_Para_ACOG.jpg) | Gestufte Gehäuseflanken mit versenkten Bolzen und Querstiften; deutlicher Rauheitsunterschied zwischen mattem Kunststoffgriff, gestanztem Gehäuse und gefräster Oberschiene. |
| 03 | [PEO M240L mit ELCAN-Optik (links)](https://commons.wikimedia.org/wiki/File:PEO_M240L_ELCAN_Left.jpg) | Massives genietetes Stahlgehäuse, sichtbare Sechskantschrauben und Scharnierbolzen am Zuführdeckel; kompakte Optik sitzt tief und bündig auf der Schiene über dem Griffbereich. |
| 04 | [Mk 48 PEO Soldier](https://commons.wikimedia.org/wiki/File:Mk_48_PEO_Soldier.jpg) | Gelochter oberer Hitzeschild mit rechtwinkligen Aussparungen über dem Lauf; klar abgesetzter Übergang zwischen oberem Hitzeschild, unterer Handschutzschiene und Gasblock. |
| 05 | [Bundeswehr MG3](https://commons.wikimedia.org/wiki/File:BundeswehrMG3.jpg) | Durchgehender kantiger Blech-Laufmantel mit langgestreckten Kühlöffnungen; matt phosphatierter dunkler Stahl reflektiert nur als schmale kühle Linie an gefasten Kanten. |
| 06 | [PKM Seitenansicht links mit Kasten](https://commons.wikimedia.org/wiki/File:2013_GAF_PK_(4).jpg) | Tief unter dem Gehäuse sitzender gepresster Stahlkasten mit senkrechten Versteifungsrippen; Lack auf den erhabenen Rippen bis auf hellen Stahl abgerieben, Staub sammelt sich in den Sicken. |

### 2. Munitionskästen & gegurtete Munition

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 07 | [.50 BMG Munitionsgurt Nahaufnahme](https://commons.wikimedia.org/wiki/File:.50_BMG_belt_(cropped).jpg) | Flaschenhals-Messinghülsen mit gerichtetem Längsglanz, am Hülsenhals durch Glühen matter und leicht bräunlich verfärbt; dunkle matte Zerfallglieder umschließen die Hülsen eng. |
| 08 | [5.56 mm M27 Zerfallgurt](https://commons.wikimedia.org/wiki/File:556belt.JPG) | Jedes Stahlgurtglied fasst doppelt um eine Hülse und hakt an der nächsten ein; harter Rauheitskontrast zwischen mattem anthrazitfarbenem Federstahl und glänzendem Messing/Kupfer. |
| 09 | [MG3 Zerfallgurt (Ober- und Unterseite)](https://commons.wikimedia.org/wiki/File:MG3_Zerfallgurt.jpg) | Sehr enger Patronenabstand (~1,1 × Hülsendurchmesser), alle Patronen streng parallel zur Laufachse; keine schwebenden Abstände zwischen den Gliedern. |
| 10 | [PEO M249 Soft Ammo Pack (Anschlussadapter)](https://commons.wikimedia.org/wiki/File:PEO_M249_Soft_Ammo_Pack.jpg) | Eigener harter Verriegelungs- und Führungskragen oben auf dem Behälter mit Schwalbenschwanz-Riegel und abgeschrägter Gurtlippe – der Kasten hängt mechanisch eingerastet, nicht stumpf angeklebt. |

### 3. Mündungsbremsen

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 11 | [M107 .50 Mündungsbremse (Gesamt)](https://commons.wikimedia.org/wiki/File:191003-Z-XK920-1044_-_M107_.50_Caliber_Sniper_Rifle_(Image_2_of_14).jpg) | Breite, gefaste Block-Mündungsbremse deutlich massiver als der Lauf; klare Gegengewichts-Silhouette vorn an der Waffe mit tiefen seitlichen Prallkammern. |
| 12 | [105 H 37 Mündungsbremse Nahaufnahme](https://commons.wikimedia.org/wiki/File:105_H_37_muzzle_brake.JPG) | Starke Wandstärke an der Mündungskrone, feine Drehspuren außen, tiefschwarzer matter Ruß innen in den Kammern und blank gescheuerte vordere Außenfase. |
| 13 | [M47 Mündungsbremse](https://commons.wikimedia.org/wiki/File:M47_main_gun_muzzle_brake.jpg) | Massive geschmiedete Prallwände mit deutlicher Materialtiefe in den seitlichen Gasöffnungen, geschwärzte Ausblaszonen und abgesetzter Gewindekragen am Laufübergang. |

### 4. Laufmäntel, Kühlöffnungen & schwere Läufe

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 14 | [MG3 Laufmantel Ansicht A](https://commons.wikimedia.org/wiki/File:31-_Special_Security_Forces_MG_3_(My_Trip_To_Al-Jenadriyah_32).jpg) | Rechteckig gefaster Laufmantel mit rhythmisch gesetzten Kühlfenstern; Schatten im Hohlraum dahinter macht die Wandstärke des Mantels sofort lesbar. |
| 15 | [MG3 Laufmantel Ansicht B](https://commons.wikimedia.org/wiki/File:50-_Special_Security_Forces_MG_3_(My_Trip_To_Al-Jenadriyah_32).jpg) | Übergang zwischen Laufmantel, Laufwechselklappe und vorderer Laufbuchse zeigt klare Fugen, Scharnierkanten und abgesetzten Rückstoßverstärker. |
| 16 | [.50 Browning M2 im Feld](https://commons.wikimedia.org/wiki/File:.50-ploeg_op_de_schietstand.jpg) | Schwerer freiliegender Lauf vor gelochtem Mantel, wuchtiger rechteckiger Verschlusskasten und breiter Gurt bestimmen selbst aus weiter Distanz sofort die Silhouette als schweres MG. |

### 5. Abgenutzter dunkler Waffenstahl & Feldgebrauch

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 17 | [USMC M249 beim Laden im Feld](https://commons.wikimedia.org/wiki/File:USMC-051210-M-4657S-014.jpg) | Heller Wüstenstaub setzt sich in allen Schraubenköpfen, Sicken und Scharnieren ab; aufgeklappter Zuführdeckel zeigt starke Scharnierbolzen, matte Oberfläche ohne Plastikglanz. |
| 18 | [PKM im Anschlag (Tageslicht)](https://commons.wikimedia.org/wiki/File:A_Romanian_Soldier_Fires_Their_Weapon_(6646455)_cropped.jpg) | Größenverhältnis zwischen Händen, Schulter, Kasten und Gurt im echten Tageslicht; dunkler Stahl wirkt gegen Haut/Stoff deutlich härter und zeigt lokale Glanzkanten nur an Graten. |

### 6. Kintsugi / Gold- & Messing-Reparaturnähte

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 19 | [BLW Gefäß mit Goldlack-Reparatur](https://commons.wikimedia.org/wiki/File:BLW_Wine_pot_with_gold_lacquer_repair.jpg) | Goldfüllung liegt körperlich über der Bruchgrenze mit leicht gewölbtem Übergang, nicht als flach aufgemalte Linie; satter metallischer Glanz gegen seidig-matte Keramik. |
| 20 | [Kintsugi-Schale (19. Jh., Cooper Hewitt)](https://commons.wikimedia.org/wiki/File:Bowl,_19th_century_(CH_18345219).jpg) | Rissverlauf ist unregelmäßig gezackt und verzweigt, variiert in der Breite und weitet sich an Ausbrüchen leicht auf; deutlicher Kontrast zwischen Bruchkante und Goldlot. |
| 21 | [Kintsugi-Schale (Cleveland Museum of Art)](https://commons.wikimedia.org/wiki/File:Clevelandart_1918.427.jpg) | Größere ausgebrochene Randstelle vollständig mit uneben geformtem Gold gefüllt; der Rand der alten Beschichtung wirft an der Naht einen feinen Schatten. |

### 7. Metall- & Wachssiegel

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 22 | [Kloster Isenhagen Wachssiegel mit Metalldose](https://commons.wikimedia.org/wiki/File:035.000_Kloster_Isenhagen_Museum_Wachssiegel_mit_Blechdose.jpg) | Das Siegel liegt tief geschützt in einer runden Metallfassung mit erhöhtem Rand; die Fassung trägt Abnutzung und Patina, während das Innere geschützt bleibt. |
| 23 | [Zeremonialsiegel 1810 (Prägung)](https://commons.wikimedia.org/wiki/File:1810_ceremonial_seal_of_the_imperial_Francis_II.jpg) | Klar gestufter Aufbau aus äußerem Wulstrand, konzentrischem Schriftring und plastischem Mittelrelief; tiefe Hinterschneidungen erzeugen starken Schattenkontrast im Streiflicht. |
| 24 | [Geprägte Siegelmarke 1920](https://commons.wikimedia.org/wiki/File:1920_CDB_Siegelmarke.jpg) | Abgegriffene erhabene Ränder wirken heller und glatter, die vertieften Ringkanäle sammeln dunklen Abrieb und geben dem runden Zeichen auch aus mittlerer Distanz Lesbarkeit. |

### 8. Waffenoptiken

| Nr. | Quelle (Wikimedia Commons) | Konkrete Beobachtungen (Aufbau, Verschraubung, Abnutzung, Rauheit) |
| --- | --- | --- |
| 25 | [AR-15 mit kompakter Optik auf Schiene](https://commons.wikimedia.org/wiki/File:20100106_AR15_Built.JPG) | Massiver Klemmfuß mit seitlichen Rändel-/Sechskantschrauben greift formschlüssig über die Schiene; kurze, leicht nach vorn geschrägte Sonnenblende schützt die tief sitzende Linse. |
| 26 | [NZ Defence Force Optik auf Schiene im Sonnenlicht](https://commons.wikimedia.org/wiki/File:20110912_WN_S1015650_0098.jpg_-_Flickr_-_NZ_Defence_Force.jpg) | Matt eloxiertes Optikgehäuse spiegelt kaum; das Glas liegt tief im Schatten der Blende und zeigt nur einen dunklen, gebrochenen Reflex statt weißem Spiegelglanz. |

## Angesehene Tutorials & Fachanleitungen

1. **PzThree – [Blender - Block Out Tips](https://www.youtube.com/watch?v=ZVB8P1bVID8)**
   Ein Blockmodell fixiert zuerst reale Abmessungen, Funktionsvolumen und Bezugskörper (Hände, Schulter, Anbauadapter), bevor Kleinteile ausgearbeitet werden. Sauber getrennte Baugruppen sichern die Silhouette aus der Ferne und erlauben schnelle Korrekturen ohne doppelte Arbeit.
2. **Grant Abbitt – [Demystifying Blender's Array & Curve Modifiers](https://www.youtube.com/watch?v=DDpedZobA5Q)**
   Bei Wiederholungen entlang einer Kurve müssen Objektursprung, Kurvenursprung und Laufachse exakt übereinstimmen, da die Kette sonst verdreht oder skaliert wird. Starre Messingpatronen im Munitionsgurt sollten als unverzerrte Einzelglieder an Tangenten-Frames statt über starke Mesh-Biegung platziert werden, damit Hülsen rund und gerade bleiben.
3. **Christopher Fraser – [The RIGHT Way to do Edge Wear (in Cycles!)](https://www.youtube.com/watch?v=EQ149bMtKRA)**
   Die Differenz zweier Bevel-Nodes mit unterschiedlichem Radius erzeugt eine rein geometriegetriebene Kantenmaske ohne unruhige Pointiness-Artefakte. Erst in Verbindung mit gerichteter Verschmutzung und Handkontakt verhindert das gleichmäßig abgeriebene „Spielzeug“-Kanten beim späteren Backen.
4. **Artekal3D – [Make Cracks and Kintsugi from scratch in Blender](https://www.youtube.com/watch?v=PR26bRFIZbQ)**
   Glaubwürdige Kintsugi-Nähte brauchen unregelmäßige, verzweigte Bruchlinien mit variierender Breite und echtem Höhenprofil statt einer gleichmäßig aufgemalten Linie. Für Patience wird der Hauptbruch daher im Mesh als echte Plattentrennung mit körperlicher Gold-Lötnaht angelegt, während feine Nebenrisse im Hochmodell folgen.
5. **Fachreferenzen PBR & Spielmaßstab:**
   - [Epic Games – Physically Based Materials in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/physically-based-materials-in-unreal-engine) (strikte Trennung von Metall und Nichtmetall: Lack und Keramik bleiben `Metallic = 0`, Glanzunterschiede kommen aus Rauheit).
   - [Marmoset – Physically Based Rendering](https://marmoset.co/posts/physically-based-rendering-and-you-can-too/) (oberste Deckschicht bestimmt die Leitfähigkeit; freigelegter Stahl nur in tiefen Abplatzungen).
   - **Helldivers 2 (Maßstab, keine Übernahme von Formen/Zeichen):** Referenzen für realistische, matt-phosphatierte Waffenstähle, gebrochene Kantenabnutzung, Ruß an Mündungsbremsen und klare Materialtrennung unter starkem Umgebungslicht.
