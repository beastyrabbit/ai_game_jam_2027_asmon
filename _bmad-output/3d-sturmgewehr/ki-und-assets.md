# SK_Rifle · KI und Quellen der Vorbereitung

2. Januar 2027 · [Messung und Übergabe](uebergabe.md)

OpenAI Codex (GPT-6.3 Astra) hat den vorhandenen Projektstand untersucht, die Fotos und Fachquellen ausgewertet, die ersten Messrechnungen erstellt und dieses Protokoll angelegt. Nach Erschöpfung des GPT-Kontingents hat Gemini Neon (High) am selben Tag die laufende Messung unabhängig gegengeprüft, auf Handschuhflächen über alle Gewehrteile, die 2.182 Fit01-Fälle sowie die A01-Visier- und Face01-Augenpunkt-Messung erweitert und die [Übergabe](uebergabe.md) fertiggestellt. Memex diente dem Abgleich mit vorhandenen Projektnotizen. Git, Python mit NumPy und Pillow dienten zum lokalen Lesen und Prüfen, der T3-Browser zur Ansicht öffentlicher Quellen. Weder KI-Tests noch Bilderzeugung, Modellbau, Exportänderungen oder Blender-Läufe.

**Übernommene Fremdassets in dieser Vorbereitung: keine.** Keine fremden Dateien, Fotos, Texturen, Scans, Marken, Formen oder Spielinhalte ins Projekt übernommen. Die Nutzungsrechte der verlinkten Werke bleiben bei den jeweiligen Rechteinhabern. Diese Liste dokumentiert reine Sichtvergleiche und erteilt keine Nutzungslizenz.

Eigene Vorarbeiten aus `3595bb76` sind das Spielgewehr der dritten Fassung, die modulare A01, deren Bewegungen, Prüfskripte, Fit01, die Kopfstudie Face01 und die bestehenden Projektansichten. Herkunft und frühere Werkzeugnutzung stehen bei diesem Stand in `_bmad-output/modelle/ki-und-assets.md`. Keine Übernahme eines fremden Modells. Die vorliegende Messung ergänzt die früheren Einträge.

## Sichtvergleich am 2. Januar 2027

Ein Gegenstand, das bestehende Spielgewehr. 27 einzeln betrachtete Fotos über [Wikimedia Commons](https://commons.wikimedia.org/wiki/Category:M4_carbine), einschließlich unterschiedlicher Aufnahmen desselben Gegenstands. Nur Materialwirkung, Nutzung und Verdeckung auswerten. Kein Nachzeichnen, Speichern oder Weitergeben. Bildnachweise und Rechte stehen auf den jeweiligen Dateiseiten.

| Foto | Beobachtung |
|---|---|
| [01](https://commons.wikimedia.org/wiki/File:12th_LCT_Marines_Participate_in_a_Marksmanship_Competition_%289274985%29.jpg) | Stark unterbrochener Abrieb oben, ruhige dunkle Flanken, matter Handschuh |
| [02](https://commons.wikimedia.org/wiki/File:160304-F-QX789-005_%2825492510632%29.jpg) | Roter Reflex sitzt im Glas, die Umfassung bleibt dunkel |
| [03](https://commons.wikimedia.org/wiki/File:170517-N-FQ994-132_%2833888848214%29.jpg) | Gegenlicht trennt Rippen und weiche Flächen |
| [04](https://commons.wikimedia.org/wiki/File:2-2CR_conduct_combined_arms_breach_rehearsal_during_AgS19_%285638092%29.jpg) | Schmale helle Stellen an den Rändern, breite Flächen wirken stumpf |
| [05](https://commons.wikimedia.org/wiki/File:2023_European_Best_Sniper_Team_Competition_%288056917%29.jpg) | Harte Sonne, Staub und braune Umgebung verändern den Grauton |
| [06](https://commons.wikimedia.org/wiki/File:22nd_MEU_Instruction_Exercise_%285256588%29.jpg) | Dunkle Silhouette vor hellem Boden von hinten |
| [07](https://commons.wikimedia.org/wiki/File:22nd_MEU_Instruction_Exercise_%285256609%29.jpg) | Über die Schulter sichtbare Oberseiten, textiler Handschuh neben hartem Metall |
| [08](https://commons.wikimedia.org/wiki/File:529th_Military_Police_Conduct_Weapons_Training_%286519945%29.jpg) | Kühle Reflexe an schmalen Kanten, dunkle Vertiefungen |
| [09](https://commons.wikimedia.org/wiki/File:BAE_FWS-I_mounted_on_M4.jpg) | Feines Gewebe, erhabene Polster und matte Gehäuse im Streiflicht |
| [10](https://commons.wikimedia.org/wiki/File:Carbine_M4_1.jpg) | Helle Reflexzone auf Metall, stumpfer schwarzer Griff |
| [11](https://commons.wikimedia.org/wiki/File:Colt_LE694CK_M4A1_Monolithic_Carbine_11.5_inch.jpg) | Geringer Eigenkontrast vor spiegelnder Fläche |
| [12](https://commons.wikimedia.org/wiki/File:Eaton_and_his_range_safety_%286021849%29.jpg) | Warmes Innenlicht und dunkle Kontaktzonen |
| [13](https://commons.wikimedia.org/wiki/File:Flickr_-_The_U.S._Army_-_Laser_Sight.jpg) | Unterschiedliche Abnutzung auf benachbarten Rippen |
| [14](https://commons.wikimedia.org/wiki/File:Holly_Harrison_sights_in_on_a_target_with_an_M-4_rifle.jpg) | Reine Silhouette im Gegenlicht, keine Farbreferenz |
| [15](https://commons.wikimedia.org/wiki/File:M4_carbine_by_SAJ.jpg) | Gebrochenes Sonnenlicht, Glanz nur stellenweise |
| [16](https://commons.wikimedia.org/wiki/File:M4_carbine_qualification_%286269763%29.jpg) | Starke Verkürzung beim Blick von oben |
| [17](https://commons.wikimedia.org/wiki/File:M4_carbine_qualification_%286269782%29.jpg) | Helm und Schulter verdecken das Gehäuse aus der Rückansicht |
| [18](https://commons.wikimedia.org/wiki/File:M4_carbine_training_%286496357%29.jpg) | Handschuhflächen, Kantenlicht und Wechsel von Stoff zu harten Flächen |
| [19](https://commons.wikimedia.org/wiki/File:M4_carbine_training_%286496359%29.jpg) | Kalter Himmelsreflex auf dunklen Flächen neben mattem Stoff |
| [20](https://commons.wikimedia.org/wiki/File:Remington_R4_Rifle.JPG) | Verschieden breite Reflexe im Kunstlicht |
| [21](https://commons.wikimedia.org/wiki/File:SPC_Esposito_M4_%287689543348%29.jpg) | Helle lokale Stelle am unteren Rand, Falten an den Fingern |
| [22](https://commons.wikimedia.org/wiki/File:SPC_Esposito_M4_%287689548122%29.jpg) | Andere Perspektive auf denselben Handschuh, matte Fingerkuppen |
| [23](https://commons.wikimedia.org/wiki/File:SPC_Karoki_M4_%287689544916%29.jpg) | Blank geriebene Kanten, große dunkle Felder |
| [24](https://commons.wikimedia.org/wiki/File:SPC_Karoki_M4_%287689546786%29.jpg) | Seitlicher Umriss und Überdeckung durch die Schulter |
| [25](https://commons.wikimedia.org/wiki/File:SPC_Reed_Jaracz_%287789447972%29.jpg) | Wenig Zeichnung im Schatten, einzelne Lichtpunkte oben |
| [26](https://commons.wikimedia.org/wiki/File:SPC_Reed_Jaracz_%287789460704%29.jpg) | Lesbarkeit aus der Entfernung |
| [27](https://commons.wikimedia.org/wiki/File:Tuna%27s_Firearm_Sales_M4.jpg) | Unterschiedliche Reflexbreite bei ähnlichem Grauwert |

## Fachquellen

- [Marmoset, Physically Based Rendering and You Can Too](https://marmoset.co/posts/physically-based-rendering-and-you-can-too/). Die oberste sichtbare Schicht bestimmt den Metallwert. Deshalb sollen intakter Lack und Gummi nichtmetallisch bleiben, Unterschiede im Glanz vor allem aus der Rauheit kommen und nur tatsächlich freigelegte Metallstellen metallisch reagieren.
- [PlayStation, Kadettenleitfaden zu Helldivers 2](https://www.playstation.com/de-de/editorial/a-beginner-s-guide-to-helldivers-2/). Betrachtet wurden [PC-Spielszene im Gegenlicht](https://gmedia.playstation.com/is/image/SIEPDC/Helldivers-2-pc-screenshot-01-en-4jan24?$800px$) und [Chemical Agents im grünen Dunst](https://gmedia.playstation.com/is/image/SIEPDC/helldivers-2-chemical-agents-warbond-screenshot-03-en-18sep24?$800px$). Im Schulterblick verschwinden große Teile der Waffe hinter Figur und Licht. Im Dunst bleiben Materialgrenzen über Glanzbreite, Umriss und die Staffelung heller und dunkler Flächen lesbar. Das ist der Vergleich für die spätere Spielansicht. Keine Gestaltungselemente übernehmen.
