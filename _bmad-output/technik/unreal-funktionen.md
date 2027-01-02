# Was Unreal 5.9 für Down Comes Heaven übernimmt

Stand 1. Januar 2027 · Windows · [5.9.0-release][ue] · [Videoanleitungen](unreal-anleitungen.md)

1. **Control Rig und IK Rig für Spare.** Die gleiche Laufbewegung für alle Soldaten verwenden. Die Hände danach genau an die eigene Waffe setzen. Im Schulterblick fällt ein schwebender Griff bei jedem Schuss auf.
2. **Substrate und bemalte Oberflächen für Rüstung und Wald.** Zuerst eine Brustplatte und ein Segelblatt im Licht des Hofs prüfen. Stoff, lackiertes Metall, freigelegte Kanten, feuchte Adern und Harz müssen schon aus Spielhöhe verschieden aussehen. Die Silhouette und die Form der Gelenke muss das Modell liefern.
3. **PCG, Wind und Berührung für den Sumpfwald.** Mit denselben Pflanzen dichte, verschieden hohe Gruppen bilden. Eine Böe wandert von Krone zu Krone. Nur bodennahe Blätter und Fäden weichen der Figur aus. Das bringt mehr Leben ins Bild, ohne jede Pflanze einzeln zu animieren.

## Sofort nutzen / Testen / Nicht nutzen

„Sofort“ heißt im passenden Programmierauftrag einsetzen. „Testen“ heißt einzeln gegen den bisherigen Stand messen. „Nicht nutzen“ gilt für den beschriebenen Zweck im Jam. Die Kosten sind Erwartungen. Die einzelnen Funktionen sind im Spiel noch nicht vermessen. Der [Projektstand](../main-status.md) nennt rund 92 Bilder/s im Schießraum. Das entspricht etwa 10,87 ms je Bild. Unter exakt gleichen Bedingungen wären bis 60 Bilder/s rechnerisch 5,8 ms frei. Diese Differenz ist keine Zusage für den Wald oder 100 sichtbare Figuren.

**Rechte in der Tabelle.** „Eigen“ erlaubt Spiel und öffentliches Repo für selbst erstellte Daten und eigenen Code. Das fertige Spiel darf die nötigen Engine-Teile gemäß [Unreal-Vertrag §§ 1–4][eula] enthalten. Im öffentlichen Repo lassen wir Engine-Code, Beispielinhalte und fremde Quelldateien weg. Diese Projektregel ist strenger als § 3. „Bedingt“ und „Extern“ sind [unten](#rechte-und-nachweise) erklärt. Keine dieser Techniken ist als solche im Jam verboten.

| Entscheidung | Funktion | Was sie hier übernimmt | Rechte | Was im ZIP und pro Bild kostet |
|---|---|---|---|---|
| Sofort nutzen | [Control Rig][rig], [Zweiknochen-IK][ik] | Griff, Rückstoß und Magazinwechsel am echten Gewehr einstellen, spart eigene Bewegungsmathematik | Eigen | Gespeicherte Posen und Clips. Nur die Feinkorrektur naher Arme laufend rechnen |
| Sofort nutzen | [IK Rig und Retargeter][retarget] | Eine Bewegung auf andere Menschen übertragen, statt je Körper neu animieren | Eigen bei eigenen Vorlagen | Einmal im Editor. Nur Zielclips packen, bei identischem Skelett direkt teilen |
| Testen | [GaiA und Kimodo][ue] | Fehlende menschliche Gesten und Laufentwürfe aus Text, Weg oder Posen | Bedingt | Nur ausgewählte Clips. Modelle und Erzeugung bleiben im Editor |
| Testen | [Motion Matching / Pose Search][mm] | Sucht beim Stoppen, Wenden und Seitwärtsschritt passende Ausschnitte. Ersetzt viele Übergangsregeln, erzeugt keine Schritte | Eigen | Clips plus Suchindex, laufende Suche pro Figur. Erst Spare gegen einfache Übergänge prüfen |
| Sofort nutzen | [Beinziele][fbik] für Läufer | Bodenkontakt auf Treppen und Wurzeln ergänzen | Eigen | Sechs Bodentests und Gelenkberechnung je naher Figur bei voller Aktualisierung. Ferne nur Clips |
| Testen | [Locomotor][loco] | Schrittfolge bei wechselndem Untergrund automatisch planen | Eigen | Experimentell, zusätzlich Steuerung und Bodentests. Nur gegen die vorhandenen elf Läuferclips vergleichen |
| Sofort nutzen | [Leader Pose][mod] | Ein Grundkörper führt fünf austauschbare Rüstungsteile | Eigen | 50 Modelle für zehn Sets, eine Bewegung, mehrere Zeichenaufträge |
| Testen | [Skeletal Mesh Merge][mod] und [Mutable][mutable] | Teile beim Wechsel zusammenführen, mit Mutable auch verdeckte Flächen ausschneiden | Eigen | Zusammenbau und Zwischenspeicher gegen weniger Zeichenaufträge abwägen. Mutable bringt Laufzeitcode und aufbereitete Daten mit |
| Testen | [MetaHuman Creator][mh] | Erst ein sichtbarer Kopf für Garrity, spart Gesichtsmodell und Mimikaufbau | Extern | Gesichtsgeometrie, Haut, Augen, Haare und Gesichtsknochen. Größe je Kopf offen |
| Nicht nutzen | MetaHuman-Vollfiguren als Massenmodell, [Game Animation Sample][gas] als Quelle | Eigener Körper und eigene Clips bleiben die gemeinsame Basis | Extern | Unsichtbare Gesichter und Hunderte unnötige Bewegungen vermeiden |
| Sofort nutzen | [Modeling Mode][model] und [Mesh Paint][paint] | Kanten abrunden, Flächen aufteilen, Abnutzung und Feuchte aufmalen | Eigen | Editorwerkzeug bleibt draußen. Mehr Geometrie, Punktfarben oder zusätzliche Masken kosten Platz |
| Sofort nutzen | [Substrate][sub] | Gemeinsames Material mit Masken für Lack, Stoff, Harz und Schlamm | Eigen | Bilder und kompilierte Varianten. Jede zusätzliche Lichtschicht kostet Rechenzeit |
| Sofort nutzen | [PCG][pcg] und [Foliage Mode][fol] | Baumgruppen nach Höhe, Neigung und Wegabstand verteilen, Lücken per Pinsel korrigieren | Eigen | Modelle einmal, Positionen vielfach. Bei vorab gespeicherten Instanzen keine Erzeugung im Spiel. Schatten und überlappende Blätter messen |
| Testen | [Procedural Vegetation Editor][pve] | Andere Astgabeln, Wurzelbögen und Blattansätze aus eigenen Bauteilen erzeugen | Eigen | Experimentelles Editorwerkzeug. Jede exportierte Variante besitzt Geometrie, Bilder teilen |
| Sofort nutzen | [Wind im Material][wpo] und örtliche Berührung | Windgewichte und Abstand zur Figur bewegen Blattspitzen, keine Physik pro Halm | Eigen | Wenig Daten, Rechenarbeit pro bewegtem Punkt und Schatten. Zahl der Einflüsse begrenzen |
| Testen | [Nanite Foliage][nf] | Dichte Kronen mit echter Geometrie, Wind über Zweige und Knochen | Eigen | Zusätzliche Daten für Geometrie und Entfernung. Speicher, Schatten und überdeckte Pixel prüfen |
| Testen | [Nanite für Figuren][nan] | Detailreiche feste Rüstungsflächen und bewegte Körper getrennt vergleichen | Eigen | Daten für Nanite und Ersatzmodell, deformierte Geometrie und Schatten. Keine Formziele für Mimik |
| Testen | [Lumen][lum] | Indirektes Licht und Spiegelungen zwischen Hof, Sumpf und Nest | Eigen | Spart vorberechnete Lichtbilder, kann Distanzfelder kosten. Epic plant auf Konsolen bei 1080p für High rund 4 ms, für Epic 8 ms |
| Sofort nutzen | [Landscape][land] | Höhen, Bodenübergänge und Kollision draußen. Höhlen, Stege und Überhänge bleiben eigene Bauteile | Eigen | Höhen- und Schichtkarten, Kollision, sichtbare Geländeabschnitte. Nur nötige Schichten |
| Nicht nutzen | [Water][water] für kleine Pfützen | Flache Wasserfläche mit Ufermaske und einzelnen Ringen genügt. Fluss mit Verlauf und Ufern separat testen | Eigen | Komplettsystem bringt zusätzliche Materialien, Wassernetz und mögliche Simulation mit |
| Sofort nutzen | [Niagara][niag] | Zwei nachlaufende Bänder für 05, kurze Sporenwolke für 23 und Hüllen für 01 | Eigen | Gemeinsame kleine Bilder, Effektcode und transparente Pixel. Anzahl und Entfernung begrenzen |
| Nicht nutzen | [Chaos Destruction][chaos] für jedes Käferteil | Acht vorbereitete Bruchstücke reichen. Einfache Chaos-Körper für den kurzen Flug testen | Eigen | Bruchdaten, Kollision und viele aktive Körper entfallen. Kein zerstörbarer Wald |
| Testen | [MetaSounds][sound] | Wenige eigene Aufnahmen für Schuss, Mechanik und Nachhall abwandeln | Eigen | Audio plus kleine Ablaufdaten. Rechenzeit pro hörbarer Stimme, gleichzeitige Schüsse begrenzen |
| Testen | [Mass Characters][ue] | Unwichtige entfernte Figuren vereinfacht zeigen und übertragen | Eigen | Experimentell. Zusatzcode und Daten für gemeinsame Darstellung, Wechsel und Speicher messen |
| Testen | [Iris][iris] | Geänderte Zustände gezielt je Verbindung senden | Eigen | Experimentell. Zusätzlicher Zustand pro Verbindung, möglicher Gewinn bei Serverzeit und Datenrate |
| Testen | [Unreal Assistant, MCP und Insights][ue] | Editor bedienen, Import prüfen, Leistung auswerten. Wiederholbare Importe weiter per Skript | Eigen bei eigenem Material | Editor und externer Dienst außerhalb des ZIP. Lokaler Aufwand, Anbietergebühren und gesendete Daten hängen vom Dienst ab |

## Bewegungen aus Text

**Einplanen als Werkzeug für Entwürfe.** [Epic][ue] nennt das Verfahren GaiA im Sequencer. Die veröffentlichten Pakete heißen [`Kimodo`][kim] und [`AnimGenOffline`][anim]. Beide für ein getrenntes Editor-Ziel aktivieren, wie in [Epics Testanleitung][ktest]. `Kimodo` zieht `PythonMLPackages` nach. `AnimGenOffline` bringt unter anderem `IKRig`, `ControlRig`, `MovieSceneAnimMixer` und Teile des Unreal Animation Framework mit. `AnimGen` ist ein anderes Paket. Das Projekt schaltet mit `DisableEnginePluginsByDefault` Pakete zunächst ab. `AnimGenOffline` enthält auch ein Laufzeitmodul. Das Spiel ohne die Erzeuger packen und die Abhängigkeiten des Clips prüfen.

- **Was vorhanden ist.** Der öffentliche Quellcode enthält die Pakete und Tests. Das allein liefert weder alle Binärinhalte noch Modellgewichte. Nach dem normalen Engine-Setup Verfügbarkeit von SOMA, Python-Arbeitsprozess, Python 3.13 und den von Epic vorgegebenen Bibliotheken einschließlich PyTorch prüfen. Kein Installationsskript aus einer Videobeschreibung übernehmen.
- **Erster Abruf.** Internet, Hugging-Face-Konto, Freigabe und Leserecht für [Meta-Llama-3-8B-Instruct][llama]. Zugang nur lokal. Die vier Textmodell-Dateien umfassen zusammen 16,06 GB, [SOMA-RP v1.2][weights] 1,13 GB. Zusammen rund 17,2 GB vor Adaptern, Python-Paketen und lokalem Zwischenspeicher. Beispielrechnung für diese Variante, keine Messung des Gesamtdownloads. Die öffentliche Paketbeschreibung legt die tatsächlich bezogene Modellversion nicht eindeutig fest.
- **Später offline.** Der Rechner erzeugt die Bewegung selbst. [Epics Test][ktest] nutzt vollständig vorliegende Modelle und `HF_HUB_OFFLINE=1` sowie `TRANSFORMERS_OFFLINE=1`. Die normale Ersteinrichtung kann den Dienst kontaktieren. Im Spiel brauchen wir weder Konto, Netzwerk, Modell noch eine bestimmte Grafikkarte für den Generator.
- **Grafikspeicher.** Auf einer CUDA-fähigen Grafikkarte mit 12 GB plausibel, ungetestet. [Epics Einstellungen][kset] nennen rund 6 GB für den 4-Bit-Textteil (NF4) und etwa 1 GB für die Bewegung. Editor, Szene und Arbeitsspeicher kommen dazu. In einer leeren Szene beginnen. Bei Platzmangel `Text Encoder Placement → CPU` wählen. `System RAM (encode on GPU)` senkt den Spitzenbedarf beim Lesen eines neuen Textes kaum. Volle Genauigkeit braucht allein rund 16 GB auf der Grafikkarte oder 32 GB für den Textteil auf der CPU. Bei fehlgeschlagener Komprimierung auf diesen Rückfall achten. Die im ersten Video genannten knapp 3 GB gelten für einen anderen Aufbau außerhalb des Editors.
- **Eigene Skelette.** SOMA erzeugt menschliche Bewegung. Übertragung auf Spare im Sequencer prüfen, bei falschen Gelenken Arm- und Beinketten sowie Grundhaltung im IK Retargeter zuordnen. [NVIDIA][card] nennt rutschende Füße, ungenaue Texttreue und fehlende Kenntnis von Gegenständen. Ein Text über ein Gewehr garantiert keinen Kontakt. Kein Modell für sechs Beine.

| Bewegung | Sinnvoller Ausgangspunkt | Was wir selbst festlegen |
|---|---|---|
| Gehen, Laufen, Rennen, Hocken, Hinlegen | Kimodo für Rhythmus, Start, Halt, Wechsel der Haltung | Schleife, Fußkontakt, Tempo und Höhe der Kollision. Fortbewegung bleibt beim Spiel |
| Winken, Beten, Warten | Gute erste Versuche, je eine kurze Geste | Handkontakt, Blick und Anfangs- und Endhaltung |
| Tragen, Essen, Schweißen | Gewichtsverlagerung und Körperhaltung als Rohfassung | Hände an Kiste, Löffel oder Werkzeug, Mundkontakt, Funken und Takt selbst setzen |
| Ausweichen, Treffer, Sterben | Nur Varianten für die sichtbare Reaktion | Weg, Trefferzeit und Ende der Bewegung aus den Spielregeln. Sicheren Bodenkontakt und Reaktion am Boden erhalten |
| Zielen, Schuss, Nachladen | Eigene Gewehrpose und getrennte Oberkörperbewegung | Waffe an Führhand, Stützhand zum Vordergriff, beim Magazinwechsel lösen. Schulterkontakt und Finger am Modell prüfen |
| Sechsbeinige Gegner | Eigene Schritte plus Bodenkorrektur | Zwei abwechselnde Dreiergruppen. Durch den Boden laufende Krallen im Ursprungsclip korrigieren, bevor die Laufzeitkorrektur dazukommt |

## Zehn mischbare Sets und vier Gesichter

[Die fünf Plätze](../spieldetails/ruestungen.md) ergeben mit zehn Teilen je Platz 100.000 vollständig angezogene Kombinationen. Wir liefern die 50 Teile, den Grundkörper und die Auswahl der getragenen Teile. Kein Modell je Kombination. Der Server prüft Besitz und Auswahl. Er verteilt fünf Kennungen, Kopf, Anbauten und Änderungen auch an später Hinzukommende. Zusammenbau, Detailstufe und Haaranzeige gehören auf den jeweiligen Spielrechner.

| Verfahren | Arbeit und Kosten bei 100 sichtbaren Figuren | Entscheidung |
|---|---|---|
| [Leader Pose][mod] | Einfach. Bei Körper plus fünf Teilen mit je einem sichtbaren Materialabschnitt beispielhaft 600 Zeichenaufträge je Durchgang. Nur der Körper wertet die gemeinsame Pose aus. Keine eigene Physik an den folgenden Teilen | Sofort für Anprobe und erste zwei Sets. Erst messen, ob diese einfachste Lösung schon reicht |
| [Skeletal Mesh Merge][mod] | Mehr Vorbereitung. Bei gemeinsamem Material und wirklich zusammengeführten Abschnitten im Idealfall 100 solche Aufträge. Erster Zusammenbau kostet Zeit und Arbeitsspeicher. Unterschiedliche Materialien, Gesichter, Waffen und Schatten kommen hinzu. Formziele gehen im Standardverfahren verloren | Bevorzugter Vergleich für viele Spieler. Kombinationen beim Wechsel erzeugen, begrenzt wiederverwenden. Vorherige Darstellung behalten, bis die neue fertig ist |
| [Mutable 1.8.0][mutable] | In 5.9 aus der Beta, im Quellcode vorhanden, standardmäßig aus. Bringt `SkeletalMerging` und `DataValidation` mit. Regelwerk für Auswahl, Ausschnitte und Materialien. Eigene Texturen je Figur und 100 gleichzeitige Aufträge können hohe Spitzen verursachen | Reif für einen Vergleich. Vorziehen, wenn dynamische Ausschnitte sichtbar besser sind und erste Begegnung, Speicher und ZIP bestehen. Kein Beleg für 100 Spieler allein durch den Versionsstatus |

**Vorgaben für 3D.** Eine Wurzel, ein vollständiges Skelett, identische Ruhehaltung, Maßstab, Gelenknamen und Reihenfolge. Keine zusätzlichen oder übersprungenen Gelenke in den mitgeführten Teilen. Gleiche Anschlussringe, Gewichte und Normalen an Hals, Armübergängen, Taille und unter dem Knie in jeder Detailstufe. Geschlossene Bereiche des Unteranzugs einzeln ausblendbar machen und je Teil eine Abdeckliste liefern. Nur vollständig verdeckte Flächen entfernen. Keine Knochen ausblenden, die benachbarte Teile führen. Wenige gemeinsame Materialplätze, dieselbe Belegung der Bildflächen, farbige Bereiche als Maske. Haltepunkte für Rückenanzeige, Marken, Abzeichen und Geräte bleiben fest. Größte Schulter und höchster Kragen müssen mit Gewehr, Kopf und Helm zugleich funktionieren.

**MetaHuman am eigenen Körper.** [Creator][mh] liefert Kopf, Haut, Augen und Gesichtssteuerung. Beim Quellcode-Bau kommen die Grunddaten laut Epic mit dem Setup. Automatisches Einrichten des Skeletts und Erzeugen der Texturen nutzen Onlinedienste. [Eigene menschliche Formen][mhimport] lassen sich anpassen. Das Ergebnis erhält die MetaHuman-Struktur. Es passt nicht automatisch an unseren Hals.

1. Garrity zuerst mit offenem Kopf. In der [optimierten Ausgabe][assembly] niedrigste brauchbare Stufe, einfache Haarkarten und kleine Texturen wählen. Gesicht separat halten. Hals und Kopf über passende gemeinsame Knochen per `Copy Pose From Mesh` nach dem Körper aktualisieren. Bei abweichenden Namen oder Achsen Zuordnung ergänzen. Gesichtsknochen separat auswerten. Keine zweite Halsbewegung. Naht im Kragen verbergen.
2. Calder mit Patience beim Zielen, Wick über der Werkzeugtasche, Tender Ovid beim Sprechen prüfen. Auf Blick, Kiefer und Hals achten. Gesicht unter ganz geschlossenem Helm abschalten, beim Abnehmen wieder zeigen. In der Ferne einfache Köpfe ohne volle Mimik verwenden. Kein individuelles Foto und keine echte Stimme als Vorlage.
3. [Epic][assembly] nennt im Mittel **unter 100 MB Speicher** für die ganze optimierte Figur und 1–2 GB für die Filmversion. Das sind keine ZIP-Größen für Köpfe. Schon zwei eigene 1K-Bilder zu je 8 Bit je Pixel mit allen Verkleinerungen belegen rechnerisch rund 2,67 MiB je Kopf vor ZIP, ohne Haare, Augen, Geometrie und Gesichtsdaten. Vier solche Paare wären rund 10,7 MiB. Das ist ein Rechenbeispiel. Erst den Aufpreis für Garrity, dann jeden weiteren Kopf einschließlich gemeinsam genutzter Dateien messen. Bei Überschreitung eigene vereinfachte Köpfe verwenden.

## Rechte und Nachweise

Am 1. Januar 2027 gegen [Regeln](https://joinaigamejam.com/#/rules), [FAQ](https://joinaigamejam.com/#/faq), [Teilnahmebedingungen](https://joinaigamejam.com/#/terms), [lokale Regeln](../../docs/rules.md) und [Änderungen](../../docs/rule-changes-2027-01-01.md) geprüft. Die Live-Seite geht vor. Die folgenden Entscheidungen sind unsere Auslegung für dieses Projekt.

- **Jam.** KI und Drittmaterial mit passenden Rechten sind erlaubt. Jedes Werkzeug samt Zweck nennen, auch für Ideen, Recherche, Programmierung, Fehlersuche und Präsentation. Fremdbeiträge nennen und erhebliche Wiederverwendung erklären. Quellen, Lizenzstand, Versionen, Arbeitsdateien und datierte Nachweise aufbewahren. Keine fremden Spielfiguren oder realen Vorbilder ohne Rechte. Ein kostenloses, vollständiges ZIP auf itch.io, keine Nachladepflicht, kein weiterer Login, keine Zusatzinstallation. Mindestens 15 Minuten mit Anfang und Ende, Mehrspieler und Erreichbarkeit erklären. Der Offline-Durchlauf und 60 Bilder/s sind unsere Abnahmeziele.
- **Unreal und GaiA.** Es gilt der [Vertrag vom 10. Dezember 2026][eula], auch für den Editor. Eigene Produkte bleiben eigene Produkte. Für die Weitergabe des Spiels § 4 einschließlich Haftungsausschluss in der Endnutzerlizenz beachten. Bei Abspann beide englischen Hinweise aus § 9(a) mit Spielname und Jahr übernehmen, Hinweise Dritter gemäß § 9(b) prüfen. Preisgeld für eine Auszeichnung fällt nach § 22 aus der Lizenzberechnung. Bei späterem Verkauf vor Veröffentlichung der kostenpflichtigen Fassung oder vor Beginn der Monetarisierung die Meldung gemäß § 20 abgeben und die Abrechnung nach §§ 21–23 prüfen. Die erste Million US-Dollar Umsatz je Produkt ist regulär ausgenommen. § 8(e) erlaubt Agenten, die Verantwortung bleibt beim Nutzer.
- **Bedingt – Kimodo.** [SOMA-RP v1.2][card] ist weltweit für kommerzielle Nutzung vorgesehen. Die [NVIDIA Open Model License][nvl] beansprucht kein Eigentum an Ausgaben und trennt sie von abgeleiteten Modellen. [Nutzungsbedingungen][ethics] beachten. Reine neu erzeugte Bewegungsdaten auf eigenem Skelett dürfen nach dieser Prüfung ins Spiel mit Preisgeld, in den Verkauf und als eigene Datei ins öffentliche Repo. Keine besondere EU-Sperre oder NVIDIA-Nennungspflicht für diese reinen Ausgaben gefunden. Vor Übernahme den tatsächlichen Modellnamen, Version und Lizenz belegen. Keine fremden Eingabeclips, SOMA-Modelle, Manny, Modellgewichte, Adapter oder Zugangsdaten beilegen.
- **Textmodell.** [Meta Llama 3 § 1][meta] umfasst den EWR. Die [Nutzungsregeln][aup] beschränken unter anderem gefährdende reale Waffen- und Militäranwendungen. Hier nur erfundene menschliche Bewegungen. `Built with Meta Llama 3` gilt für die Weitergabe der Materialien, Ableitungen oder eines Produkts, das sie nutzt. Unser Spiel spielt nur fertige Clips ab. Im Werkzeugnachweis den Hinweis vorsorglich aufnehmen. Beim Weitergeben der Modelle selbst gelten zusätzliche Pflichten. [Epics Paket][kmod] nennt außerdem [Kimodo-Code, Apache 2.0](https://github.com/nv-tlabs/kimodo/blob/main/LICENSE) und [LLM2Vec](https://github.com/McGill-NLP/llm2vec). Kein solcher Code geht in unsere Clips ein.
- **Extern – MetaHuman.** [Epic nennt für den integrierten Creator die Unreal-Lizenz][mhlic] und erlaubt auch KI-gestützte Arbeitsabläufe. Die FAQ untersagt, Figuren und Animationskurven für Datenbanken, Training oder Tests von KI zu nutzen. Das betrifft auch Ausgaben zur Nachbildung der Funktion. Die aktuelle Engine-Lizenz wiederholt diesen Wortlaut nicht. Wir folgen der engeren FAQ. Bewegungen auf dem eigenen Körper erzeugen, Kopf erst danach verbinden. Keine Gesichtsdateien oder Aufnahmen an Bildmodelle schicken. Die FAQ gestattet verpackte eigene Figuren auch auf Marktplätzen. Das klärt nicht pauschal jede mitgelieferte Datei. Für frühere Downloads unter dem [Epic Content License Agreement][ecla] gilt zusätzlich der MetaHuman-Zusatz mit UE-Bindung und beschränkter Quellweitergabe. Spiel ja, Rohköpfe samt Epic-Daten bei uns privat halten.
- **Extern – Game Animation Sample.** Die [Fab-Seite][gas] zeigt Standard License und „Allows usage with AI: No“. Die [Fab-Lizenz][fab] untersagt bei NoAI Datensätze für generative KI, Entwicklung solcher Programme und Trainingseingaben. Ein unabhängig KI-unterstütztes Spiel ist damit nicht pauschal ausgeschlossen. Frühere Erwerbe unter [Epic Content License Agreement § 5][ecla] können sogar Eingaben allgemein ausschließen. Eingebettete Nutzung im fertigen Spiel ist mit passender Lizenz möglich. Keine Weitergabe der offenen Dateien an die Öffentlichkeit. Für unseren Agentenablauf nur die Technik studieren, keine Beispieldaten importieren oder an einen Agenten geben. Motion Matching mit eigenen Aufnahmen bleibt möglich.
- **Ablage.** Externe Quellen getrennt und ausgeschlossen halten, etwa unter `game/Content/External/`. Vor Übernahme Ausschluss tatsächlich prüfen. Nur die eigene Anbindung und Bezugsliste veröffentlichen. Niemals einen externen Agenten mit unbeschränktem Zugriff auf diese Ordner oder Anmeldedaten verbinden.

**Werkzeugnachweis für diese Recherche, 1. Januar 2027.** OpenAI Codex (GPT-6.3 Astra) für Recherche, Technikvergleich, Lizenzprüfung und Aufträge. YouTube mit Gemini für Videozusammenfassungen und Zeitstellen, Modellversion nicht angezeigt. Context7 für die Suche in der Dokumentation. Keine fremden Assets, kein erzeugter Spielinhalt. Kimodo, Llama, MetaHuman, Unreal Assistant und die in Videos gezeigten Dienste wurden für diese Arbeit nicht betrieben. Bei tatsächlicher Nutzung Werkzeug, Modell, Zweck, Ergebnis, Lizenz und Quelle im gemeinsamen Techniknachweis ergänzen.

## Einzelaufträge für die Programmierung

Ergänzung zu [Aufträgen](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/db23e02/_bmad-output/technik/auftraege.md), [Aufbau](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/db23e02/_bmad-output/technik/projektaufbau.md) und [Budget](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/db23e02/_bmad-output/technik/empfehlung.md). Ein Auftrag je Commit. `Source` meint `game/Source/Outpost/`, `Content` meint `game/Content/`. C++ für Logik, JSON unter `Content/Data/` für Werte. Pakete einzeln begründet in `game/Outpost.uproject` aktivieren. Für Live-Tests mit KI ist je Lauf eine eigene Freigabe erforderlich. Die Aufträge umfassen keine Installation oder Beschaffung.

**Gemeinsame Abnahme.** Gleiche Fahrt vom Hof zum Sumpf und ins Nest, gleiche Sicht, Gegnerzahl und Auflösung. Pro Vergleich genau eine Änderung. Frischer Start, Wiederholung und Wechsel unter Last getrennt messen. Vorher und nachher ZIP-Bytes, entpackte Bytes, Grafikspeicher, Prozessor- und Grafikzeit je Bild, 99. Perzentil, Spitzen und Bilder über 16,67 ms protokollieren. Mindestens 60 Bilder/s bei 1920 × 1080 auch im Gedränge. Die Zeiten der parallel arbeitenden Prozessoren getrennt bewerten. Änderungen mit neuen Rucklern oder sichtbaren Fehlern zurückstellen. Bei Bildvergleichen gleiche Kamera, Belichtung und Licht verwenden.

Die Planung in dezimalen MB umfasst 150 für Programm, 120 Welt, 75 Gegner, 20 Bosse, 35 Figuren samt Waffen und Begleitern, 40 Ton und 10 Oberfläche samt Effekten. Bei über 480 MB schlägt der interne Test fehl. Die Jam-Grenze sind 512 MiB (536.870.912 Bytes), 2 GiB entpackt, höchstens 10.000 Einträge, 512 MiB je Datei, maximal 200-fache Ausdehnung pro Datei und insgesamt, Stored oder Deflate. Auf frischem Windows ohne Konto, Installation und Internet starten. Ergebnisse pro Auftrag mit genauen Befehlen, Messwerten, Bildern und offenen Fehlern festhalten.

### U1 · Spare hält das Gewehr, nach 6a mit 6b

- **Ziel und Dateien** — `Source/OutpostCharacter.*`, `Content/Core/Animation/`, `Content/Weapons/` und `Content/Data/weapons.json`. Eine gemeinsam verwendete Bewegung je Aktion.
- **Umsetzung** — Haltepunkte für rechte Hand, Vordergriff, Magazin und Schulter importieren. Grundpose im Control Rig speichern, linke Hand nach der Oberkörperdrehung ausrichten. Beim Nachladen Ziel wechseln. Bewegung aus `OutpostMovement`, Treffer aus bestehender Schusslogik. Einen eigenen Clip erst auf Spare, dann auf einen zweiten Körper übertragen. Kimodo nur als getrennten Versuch für Winken und zwei Schritte einsetzen.
- **Abnahme** — Vorwärts, rückwärts, quer, beim Ausweichen, in der Hocke, im Liegen, beim Waffenwechsel und mit 150 ms Netzverzögerung prüfen. Kein Gleiten am Griff, keine Schulter im Visier, kein zusätzlicher Schuss oder doppelter Vortrieb. Zielclip funktioniert bei abgeschalteten Erzeugern. Erst bei genügend eigenen Starts, Stopps und Wendungen `PoseSearch` mit gleicher Eingabefolge gegen einfache Übergänge messen.
- **Schulterpunkt** — Jede Figur hat ihr eigenes Ziel für den Schaft. Im Spiel gilt die wechselbare Figur mit `Shoulder_R` (16 / 26 / 166) cm aus `spare/modules/sizes.json`. Das ältere feste Vergleichsmodell hat (14,653 / 24,641 / 151,875) cm aus `Spare.json`. Die 14,125 cm Höhenunterschied sind kein gemessener Spalt. Auf `jam/spiel` 95bc667 steht der richtige Wert in `GetSpareShoulderRRefCS()`, aber nur ein Test ruft die Funktion auf. **Ob der Schaft an der Schulter anliegt, ist nicht belegt.** Nach dem ersten Bau mit Sturmgewehr und Patience am Bild prüfen. Messung der 3D-Leitung am Modell 3595bb7, Rüstung A01 Mittel, stillstehende Zielhaltung, zweimal unabhängig gerechnet: `Stock` liegt 4,68 mm vor der Schulterfläche, zwischen Schaftgummi und Platte bleiben mindestens 2,62 mm Luft. Die beiden Bezugspunkte liegen dabei genau aufeinander, der Punkt allein beweist also keinen Kontakt. Modelle bleiben unverändert, bis das Bild aus dem Spiel vorliegt.
- **Schulterpunkt je Körpergröße** — Ein fester Punkt reicht für den Charakter-Editor nicht. Messung der 3D-Leitung mit dem festen Punkt, plus ist Luft, minus steckt im Anschlag: F155 +17,67, M168 +1,13, F177 −6,37, M185 +11,99, M190 +2,62, F194 +1,97, M205 −5,43 mm. Mit eigenen Punkten liegt der Schaft rechnerisch an und beide Hände erreichen ihre Ziele. Offen sind Handschuhflächen, weitere Größen und der fehlende Augenpunkt bei A01. Jede Körperform bekommt deshalb ein eigenes `Shoulder_R` in den Exportdaten, das Spiel liest den Wert zur gewählten Figur. Waffe, Rüstung und Schusslogik bleiben gleich. Umsetzung im Code erst mit dem Charakter-Editor. Der erste Bau nutzt nur A01 Mittel und ist nicht betroffen. [Main]

### U2 · Schnittstellen und Materialprobe, mit 6b

- **Ziel und Dateien** — `Content/Core/Materials/`, `Content/World/Kit/`, `game/tools/import_models.py`. Rüstung, Schirmbaum und Segelblatt im gleichen Licht wie die Vorlagen vergleichen.
- **Umsetzung** — Im Modelliermodus an einer Kopie die wichtigsten Kanten abrunden. Normalen und Lichtkante aus Spielhöhe prüfen. Punktfarben beim Import erhalten. In `Project Settings → Rendering` Substrate und das auf Geschwindigkeit ausgelegte `Blendable GBuffer` prüfen. Pro Materialfamilie eine einfache Schicht als Ausgangspunkt. Mit Masken Rauheit, Metall, Stoff, Rinde und feine Adern trennen. Zweite Schicht nur im direkten Vergleich für Harz oder Lack.
- **Abnahme** — Unbearbeitetes und bearbeitetes Modell nah, aus Schulterhöhe und fern im Hof zeigen. Materialwechsel auch ohne Farbunterschied erkennbar. Rote Windgewichte, Licht und Harz bleiben beim zweiten Import unverändert. Detailänderungen am Modell in die Quelle übertragen.

### U3 · Rüstungswechsel und Lastvergleich, nach U1 und U2

- **Ziel und Dateien** — `Source/OutpostEquipment.*`, `Source/OutpostCharacter.*`, `Content/Data/armour.json`, `Content/Core/Armour/`, `Source/Tests/`. Dieselben Daten für alle drei Verfahren.
- **Umsetzung** — Zuerst zwei Sets per `SetLeaderPoseComponent`, dann `FSkeletalMeshMerge` mit zusammengelegten Materialabschnitten und getrennt davon `Mutable` mit fünf Auswahlen und Ausschnitten. Laufende Wechsel nummerieren, verspätete Ergebnisse verwerfen. Zwischenspeicher nach Teilen und Detailstufe begrenzen. Kopfform und Rückenanzeige getrennt halten. Seltenheit oder wechselnder Lebensstand dürfen keinen Neuaufbau auslösen.
- **Abnahme** — Alle 32 Mischungen der ersten beiden Sets, später alle 100.000 Datensätze automatisch auf gültige Teile und Abdeckungen prüfen. Je angrenzendem Paar alle Kombinationen in fünf Posen auf Löcher und Überschneidungen prüfen, extreme Mischungen fotografieren. Ein Teil wechseln, Helm abnehmen, später beitreten und ungültige Kennung ablehnen. 100 gleiche und 100 verschiedene Figuren gleichzeitig laden, dann zehn Wechsel auf einmal. Zeichenaufträge, Aufbauzeit und Speicher nach wiederholten Wechseln vergleichen. Nach Set eins gemeinsamen Anteil und Mehrkosten von Set zwei getrennt ausweisen.

### U4 · Garritys Kopf, nach U3

- **Ziel und Dateien** — `Source/OutpostCharacter.*`, private externe Kopfdateien, eigene Bezugsliste. Helm und Kopf unabhängig wechseln.
- **Umsetzung** — Eigener einfacher Kopf als Vergleich. Optimierten Kopf mit eigener Halspassung ausprobieren. Körper vor Gesicht auswerten. Nur nahe sichtbare Gesichter aktualisieren. Größenvergleich ohne Kopf, mit Garrity, mit vier Köpfen jeweils bei gleichem Inhalt.
- **Abnahme** — Wenden, Ausweichen, Hocken, Rufen und Zielen ohne Halslücke, Doppelbewegung oder durchscheinende Haare. Fehlende externe Daten ergeben einen funktionierenden Ersatz. Nur übernehmen, wenn Figuren, Waffen und Begleiter zusammen im Budget bleiben.

### U5 · Käferfüße und Treffer, nach 6a

- **Ziel und Dateien** — `Source/OutpostEnemy.*`, `Content/Enemies/Beetle/Runner/` und `Content/FX/`. Die elf Clips und acht vorbereiteten Teile weiterverwenden.
- **Umsetzung** — Auf ebener Fläche bei 492 cm/s zuerst alle Krallenspitzen über den gesamten Zyklus und beim Sterben prüfen. Fehler an die Modellquelle zurückgeben. Im Standabschnitt nahe Füße auf dem Boden halten, beim Abheben lösen. Reichweite begrenzen und Korrektur weich ausblenden. Gegen `Locomotor` mit versetzten Schrittgruppen testen. Server meldet verlorenes Teil, Spielrechner zeigt das kurze Wegfliegen. Keine Physikdaten pro Bild senden.
- **Abnahme** — Ebene, Rampe, Treppe und Wurzel mit 1 und 40 Läufern. Kein gemeinsames Hüpfen, Einsinken oder Knacken an der Entfernungsgrenze. Abgetrennte Teile bleiben nach erneutem Beitritt weg. Reduzierte Darstellung und Reaktion am Boden erhalten.

### U6 · Wald und Durchgänge, nach 2 und 3

- **Ziel und Dateien** — `Content/World/TheLenience/RestfulMire/`, `Content/World/Kit/`, `Source/OutpostArena.*`. Eine begehbare Gruppe aus 01, 05 und 11 nach [Artenblatt und Bewegung](../concept-art-welt/3d/arten/bewegung.md).
- **Umsetzung** — Landschaft als Untergrund, Wasserprobe einmal als Fläche und einmal mit `Water`. `PCG` mit festem Startwert, Flächenabtastung, Ausschlüssen für Wege und Ziele, Mindestabstand und gruppierten Instanzen. Für 05 Astgabeln und für 02 Wurzelbögen mit PVE abwandeln. Fertige Instanzen vorab speichern, keine doppelte Erzeugung beim Laden. Bestehende graue Räume bleiben maßgeblich für begehbare Flächen.
- **Abnahme** — Hauptwege 4 m breit und hoch, Durchgänge stimmen mit Kollision und Navigation überein. Nach Neubau und bei zwei Spielern dieselben festen Hindernisse. Blick vom Dach und Wechsel der Detailstufen ohne springende Kronen. Gewässer dürfen Wege und Nest nicht verschieben.

### U7 · Wind, Berührung und Luft, nach U6

- **Ziel und Dateien** — `Content/Core/Materials/`, `Content/FX/Forest/` und `Source/OutpostFoliage.*`. Berührung lokal zeigen.
- **Umsetzung** — A verwendet rote Gewichte, wandernde Böen, begrenzte nahe Figurpositionen und feste Blattansätze. Aufhängung vor Pendel und Kapsel bewegen. B verwendet [Dynamic Wind][wind] an geeigneten Pflanzen mit Knochen. [5.9][ue] ergänzt Kräfte durch Druckbereiche. `DynamicWind.Force.Enable` prüfen, `DynamicWind.Mode` 0 gegen 1 vergleichen. Nur berührte Instanzen vorübergehend einzeln simulieren. Kein doppelter Wind im Material. `Niagara` für zwei getrennte Bänder je Kern, schwache Sporen beim Streifen und seltene Häutchen.
- **Abnahme** — Allein und zu sechst gehen, rennen, stehen und rückwärts herausgehen. Blätter bleiben beim Stehen weggebogen und federn beim Verlassen zurück. Hintergrund folgt einer gemeinsamen Böe. Fäden und Sporen verdecken weder Ziele noch Warnungen. Bei Kostenüberschreitung zuerst entfernte Effekte und Kontaktbereiche reduzieren.

### U8 · Sicht und Licht, nach U2, U3 und U6

- **Ziel und Dateien** — `game/Config/DefaultEngine.ini`, `game/Config/DefaultScalability.ini`, Vergleichsszene und Materialinstanzen. Sonnenlicht im Hof und lesbare Gegner im Nest.
- **Umsetzung** — Lumen aus, Medium und High bei identischer Belichtung vergleichen. Danach jeweils nur eine Gruppe auf Nanite umstellen, zuerst Geländeobjekte, dann Pflanzen, dann eine Figur ohne Formziele. Für Figuren Animationsdetail gesondert einstellen. Fremde Beispielkarten vermeiden.
- **Abnahme** — Schneller Schwenk vom Dach, Durchlaufen von Blättern, dunkler Gang und 100 Figuren mit Schatten. Flimmern, Lichtlecks, fehlende Materialien und Silhouetten prüfen. Schnellste überzeugende Stufe mit funktionierender einfacher Alternative dokumentieren.

### U9 · Schuss und Umgebung, nach Freigabe des Schießgefühls

- **Ziel und Dateien** — `Source/OutpostAudio.*`, `Content/Audio/`. Dieselbe Waffe bleibt am Klang erkennbar.
- **Umsetzung** — Mit dem Paket `Metasound` aus wenigen eigenen Geräuschen Anschlag, Mechanik und Raumanteil zusammensetzen. Stimmen begrenzen und nahe eigene Schüsse bevorzugen. Bestehenden Ton zum Vergleich erhalten.
- **Abnahme** — Einzelschuss und Dauerfeuer bei 40 Gegnern vergleichen. Keine Übersteuerung oder abgeschnittenen eigenen Schüsse. Zeit für Audio, Zahl der Stimmen und Paketanteil neben Sprache und Musik melden.

### U10 · Mass und Iris, als Ergänzung zu 5 und 7

- **Ziel und Dateien** — `Source/Outpost.Build.cs`, `Source/OutpostEnemy.*`, `game/Config/DefaultEngine.ini`, `game/tools/loadtest.ps1`. Zahl der sichtbaren Spieler und wachen Gegner messen.
- **Umsetzung** — Standardübertragung als Vergleich. Erst [Mass Characters][mass] für entfernte Statisten mit Wechsel zur vollständigen Figur testen. Gruppe, Angreifer, Ziele und Bosse priorisieren. Separat [Iris aktivieren][intro], Unterstützung im Modul, registrierte Unterobjekte und Filter für Phasen prüfen. Dann erst zusammen messen. Keine rein optische Menschenmenge als Beweis für Netzlast werten.
- **Abnahme** — 10, 50, 100, 150 Bots mit 200 und 300 wachen Gegnern verteilt und auf einem Haufen, zusätzlich 1, 4 und 8 Nestgruppen. Ziel bei 100 Bots und vier Gruppen mindestens 20 Serverschritte/s und höchstens 150 kbit/s je Spieler. Bei 150 ms Verzögerung bleiben Ausweichen, Phasen und Treffer korrekt. Wiederholte Wellen dürfen den Speicher nicht dauerhaft erhöhen. Getrennte Messung mit sichtbarem Spiel und bildlosen Bots.

### U11 · Editorhilfe, getrennt vom Spiel

- **Ziel und Dateien** — `game/tools/` und lokales Editorprofil. Einen Import und eine Leistungsmessung zuverlässig prüfen.
- **Umsetzung** — [Unreal Assistant][assistant] kann über ACP einen externen Agenten einbinden. Unreal MCP stellt Editorfunktionen bereit, Insights MCP liest Messungen. Zuerst nur ausgewählte eigene Datei und Abmessungen lesen. Nur lokale Verbindung und benötigte Werkzeuge freigeben. Änderungen, Versionsverwaltung, externe Dienste und fremde Inhalte getrennt sperren. Wiederholbares als geprüftes Python-Skript ablegen.
- **Abnahme** — Abmessungen stimmen mit 6a überein, keine Änderung beim Lesetest, keine Zugangsdaten in Protokollen. Derselbe Import funktioniert ohne Assistenten. Keine Editor- oder Modellabhängigkeit im Spiel.

[ue]: https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes
[rig]: https://dev.epicgames.com/documentation/en-us/unreal-engine/control-rig-in-unreal-engine
[ik]: https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-two-bone-ik-in-unreal-engine
[retarget]: https://dev.epicgames.com/documentation/en-us/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine
[mm]: https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-matching-in-unreal-engine
[fbik]: https://dev.epicgames.com/documentation/en-us/unreal-engine/control-rig-full-body-ik-in-unreal-engine
[loco]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/Animation/Locomotor/Locomotor.uplugin
[mod]: https://dev.epicgames.com/documentation/en-us/unreal-engine/working-with-modular-characters-in-unreal-engine
[mutable]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Mutable/Mutable.uplugin
[mh]: https://dev.epicgames.com/documentation/en-us/metahuman/getting-started-with-metahuman-creator-in-unreal-engine
[mhimport]: https://dev.epicgames.com/documentation/en-us/metahuman/metahuman-creator-import-tools-in-unreal-engine
[assembly]: https://dev.epicgames.com/documentation/en-us/metahuman/assembly
[model]: https://dev.epicgames.com/documentation/en-us/unreal-engine/modeling-mode-in-unreal-engine
[paint]: https://dev.epicgames.com/documentation/en-us/unreal-engine/mesh-paint-mode-in-unreal-engine
[sub]: https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-substrate-materials-in-unreal-engine
[pcg]: https://dev.epicgames.com/documentation/en-us/unreal-engine/procedural-content-generation-overview-for-unreal-engine
[fol]: https://dev.epicgames.com/documentation/en-us/unreal-engine/foliage-mode-in-unreal-engine
[pve]: https://dev.epicgames.com/documentation/en-us/unreal-engine/procedural-vegetation-editor-in-unreal-engine
[wpo]: https://dev.epicgames.com/documentation/en-us/unreal-engine/world-position-offset-material-functions-in-unreal-engine
[nf]: https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage
[nan]: https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine
[lum]: https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine
[land]: https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-outdoor-terrain-in-unreal-engine
[water]: https://dev.epicgames.com/documentation/en-us/unreal-engine/water-system-in-unreal-engine
[niag]: https://dev.epicgames.com/documentation/en-us/unreal-engine/how-to-create-a-ribbon-effect-in-niagara-for-unreal-engine
[chaos]: https://dev.epicgames.com/documentation/en-us/unreal-engine/destruction-overview
[sound]: https://dev.epicgames.com/documentation/en-us/unreal-engine/metasounds-in-unreal-engine
[iris]: https://dev.epicgames.com/documentation/en-us/unreal-engine/iris-replication-system-in-unreal-engine
[intro]: https://dev.epicgames.com/documentation/en-us/unreal-engine/introduction-to-iris-in-unreal-engine
[wind]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/DynamicWind/DynamicWind.uplugin
[mass]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/MassCharacters/MassCharacters.uplugin
[assistant]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/AIAssistant/AIAssistant.uplugin
[kim]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/Animation/Kimodo/Kimodo.uplugin
[ktest]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/Animation/Kimodo/Source/Kimodo/Private/Tests/HOW_TO_RUN_TESTS.md
[kset]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/Animation/Kimodo/Source/Kimodo/Public/KimodoSettings.h
[kmod]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/Animation/Kimodo/Source/Kimodo/Private/KimodoModule.cpp
[llama]: https://huggingface.co/meta-llama/Meta-Llama-3-8B-Instruct/tree/main
[weights]: https://huggingface.co/nvidia/Kimodo-SOMA-RP-v1.2/tree/main
[card]: https://huggingface.co/nvidia/Kimodo-SOMA-RP-v1.2
[nvl]: https://www.nvidia.com/en-us/agreements/enterprise-software/nvidia-open-model-license/
[ethics]: https://www.nvidia.com/en-us/agreements/trustworthy-ai/terms/
[meta]: https://github.com/meta-llama/llama3/blob/main/LICENSE
[aup]: https://github.com/meta-llama/llama3/blob/main/USE_POLICY.md
[eula]: https://www.unrealengine.com/eula/unrealengine
[ecla]: https://www.unrealengine.com/eula/content
[mhlic]: https://www.metahuman.com/en-US/license
[gas]: https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016
[fab]: https://www.fab.com/eula
[anim]: https://github.com/UnrealEngine/UnrealEngine/blob/5.9.0-release/Engine/Plugins/Experimental/Animation/AnimGenOffline/AnimGenOffline.uplugin
