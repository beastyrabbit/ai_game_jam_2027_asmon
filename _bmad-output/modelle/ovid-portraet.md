# Ovid im Werkstattlicht

Lokale Blender-Studie vom 2. Januar 2027. Die vorhandene Spielfassung bleibt unverändert. Die Bilder zeigen die hochaufgelöste Figur in Cycles. Unreal 5.9 und der Vergleich mit MetaHuman stehen aus.

## Vorlagen und Beobachtungen

Vor dem Umbau wurden Bildreihen zu älteren Männern, Haut im Seitenlicht, alten Händen, Messgewändern, Mitren, Seide, Leinen, Werkzeugtaschen und Ölkännchen angesehen. Nur die gesondert in ki-und-assets.md genannten CC0-Materialien fließen in die Figur ein. Die folgenden Fotolinks sind Beispiele zum Nachprüfen. Die Spielreferenz dient der Beurteilung von Licht, Materialwechseln und Gebrauchsspuren. Keine Rüstung, Figur oder Kennzeichnung wurde übernommen.

## Anleitungen und Anwendung

Die Videos wurden an ausgewählten Stellen betrachtet. Die Übertragung auf die Figur ist unsere eigene Arbeit.

- [Körper · FlyCat](https://www.youtube.com/watch?v=Lx4CZBeotw4) zeigt, wie sich Muskelgruppen und Gelenke vor der Oberflächengestaltung beurteilen lassen. Dafür gibt es den eigenen Kontrollkörper im Unteranzug, an dem sich die Schulter und beide Hände ohne verdeckende Kleidung bewegen lassen.
- [Kopf · SpeedChar](https://www.youtube.com/watch?v=oY9XybQRxzQ) zeigt das Verhältnis von Augenhöhle, Nasenrücken und Mund im Profil. Bei Ovid habe ich zuerst Brauenwulst, Jochbein, Kinn und eingefallene Wangen im Netz geformt und die unterschiedlich tiefen Lider daran angepasst.
- [Haut · PixelicaCG](https://www.youtube.com/watch?v=CEHXcS0Bv2E) und [Epics Anleitung](https://dev.epicgames.com/documentation/unreal-engine/creating-human-skin-in-unreal-engine) trennen Hautfarbe, Lichtstreuung und Oberflächenstruktur. Die feine Struktur folgt der ungebogenen Haut, damit sie an den Fingern beim Greifen mitläuft. Für Stirn, Nase, Lippen, Handrücken und Gelenke gelten verschiedene Glanzwerte.
- [Augen und Glanz · TomCAT](https://www.youtube.com/watch?v=_l3su14sxUI) behandelt die Wirkung einzelner glänzender Partien. Ovid hat radial aufgebaute Iriden, eine eigene reflektierende Augenoberfläche und schmale feuchte Lidränder. Die Brauen und Wimpern bestehen aus einzeln verjüngten Härchen.
- [Hände · Anatomy for Sculptors](https://anatomy4sculptors.com/blog/realistic-hands-for-artists/) unterscheidet den Verlauf der Strecksehnen von den oberflächlichen Venen und zeigt das Volumen der Knöchel. Die Handrücken erhielten eigene Venen über den bereits ausgeformten Sehnen. Die Finger schließen zeitversetzt und der Daumen schwenkt am Zeigefinger vorbei.
- [Ausrüstung · FlyCat](https://www.youtube.com/watch?v=hQhTGMk47qI) zeigt die getrennte Konstruktion von tragenden Lagen und aufgesetzten Beschlägen. Die Tasche behält ihre zwei Gürtellager und die getrennten Innenfächer. Beim Gefäß tragen zwei Ketten die Last und erlauben ein Pendeln unterhalb des Griffes.
- [Kopfbedeckung · Blender Secrets](https://www.youtube.com/watch?v=vRnblP1WXas) leitet die Passform direkt von der Kopfoberfläche ab. Hier bestimmen Strahlen zur tatsächlichen Kopfhaut den unteren Rand und ein umlaufendes Lederpolster. Reif, Fächer und Bänder folgen dem Kopfknochen.
- [Gewicht · Sir Wade](https://www.youtube.com/watch?v=ZYKAMCZq2UI) demonstriert das zeitliche Verhältnis zwischen Zug und Reaktion des Körpers. Auf den Griff folgen das Absinken der Schulter und die Gegenbewegung der Hand. Die Aufhängung reagiert auf die Beschleunigung mit einem gedämpften Pendel.
- [Stoff · Blender-Handbuch](https://docs.blender.org/manual/en/latest/physics/cloth/settings/shape.html) unterscheidet zwischen festen Haltepunkten und beweglichen Verbindungen im Schnitt. Die Probe behält die vorausberechnete Beugung des linken Ärmels mit geführter Manschette. Rechts folgen Stoffbahnen und Nähte gemeinsam dem Zug der Schulter und dem Unterarm, mit stärkerer Bindung am Handgelenk. Die neuen Gewebe richten sich nach den Koordinaten der Schnittteile.

## Vergleich der Bereiche

| Teil und Vergleich | Was die Vorlage zeigt | Was die Probe zeigt | Was offen bleibt |
| --- | --- | --- | --- |
| [Gesicht im Profil](https://www.pexels.com/photo/shallow-focus-photography-of-man-in-yellow-top-facing-sideways-2969470/) | Tiefe Augenhöhlen, eigene Silhouette von Nase und Kinn | Asymmetrische Brauen, Wangengrube, abgesenkte Mundwinkel und kantigeres Kinn | Der Gesichtsausdruck ist fest. Die Wangenkante wirkt im Streiflicht noch zu scharf. |
| [Haut im Nahlicht](https://commons.wikimedia.org/wiki/File:Human_Skin.jpg) | Kleine, unregelmäßige Felder mit gerichteten Furchen | Fotostruktur, unterschiedlich glänzende Hautzonen, Altersflecken, Falten, dunklere Bartregion und einzeln gesetzte Stoppeln | Ein Foto liefert keine gemessenen Tiefen. Die Struktur ist im Gesicht feiner als an den Händen. An den Lidern fehlen eigene Porenfelder. |
| [Augen und Schläfen](https://www.pexels.com/search/old%20man%20portrait/) | Weicher Schatten der Lider auf dem Auge, feuchte Kante, unregelmäßiger Haaransatz | Runde Iris und Pupille, glänzender Augapfel, Lidrand, tiefere Unterlider, einzelne Brauenhaare und graue Schläfen | Augenweiß und Blick wirken noch starr. Kurzer Blickwechsel beim Greifen, bisher kein Blinzeln oder freies Verfolgen eines Ziels. Unter der Krone endet das Schläfenhaar. |
| [Hände](https://www.pexels.com/photo/expressive-black-and-white-shot-of-an-elderly-hand-32242646/) | Sichtbare Knöchel, Haut über Sehnen und feine Querfalten | Geformter Handrücken, Venen, unterschiedlich gebeugte Finger und nahezu geschlossener Kontakt | Keine lastabhängige Kompression der Kuppen. Der Daumenballen und die Nägel sind noch glatt. |
| [Messgewand](https://churchsupplywarehouse.com/products/101-6409-baroque-6409-vestments) und [Seide in Bewegung](https://www.pexels.com/photo/sensual-woman-in-silk-dress-on-coast-at-sunset-3527320/) | Schwere Bahnen, breite Lichtwechsel auf Seide, kurze Falten an Manschetten | Getrennte Gewebe, gerichteter Glanz auf Brokat, stärkere Struktur auf Leinen, Ablagerung am Saum und Öl auf der Arbeitsseite | Ärmel und Schultern folgen einer einzelnen Bewegung. Freies Gehen, Wind und wechselnde Bewegungsrichtungen sind ungeprüft. |
| [Kopfbedeckung](https://www.google.com/search?tbm=isch&q=bishop+mitre+head+close+up) | Die Last sitzt am unteren Rand auf der Stirn | Innenband nach der Kopfhaut, schräge Doppelkordeln auf der dunklen Borte, Aufbau am Kopf befestigt | Kein dynamisches Nachgeben des Polsters. |
| [Gürtel und Werkzeug](https://www.occidentalleather.com/products/legacy-starter-tool-belt-setup) | Lager tragen die Last, Leder wölbt sich über Werkzeug, Kanten polieren sich | Beschläge greifen in den Gürtel, Tasche mit Fächern, Griff mit seitlichen Endstücken und Ketten | Das Leder um den Inhalt ist noch zu eben. Die Tasche pendelt nicht mit. |
| [Spielvergleich](https://atomhawk.artstation.com/projects/VJAnlR) | Klare Schichtung aus mehreren Entfernungen, Gebrauch an exponierten Kanten | Lesbare Trennung zwischen Messing, dunkler Stola, Robe und Leder | Die Referenz ist ein Entwurf. Die Wirkung im laufenden Spiel und auf niedrigeren Detailstufen ist nicht nachgewiesen. |

## Grenzen der Bewegung

Die Aufnahme beginnt bereits mit dem Griff in der geöffneten Hand. Es ist eine Bewegungsstudie zum Schließen und Tragen. Das Gefäß wird nicht vom Boden gehoben. Die rechte Schulter sinkt unter Zug um bis zu 1,22 cm ab. Hand und Griff verwenden dieselbe Verschiebung. Die Ketten folgen gemeinsam dem Pendel um die Griffachse. Einzelne Glieder haben keine eigene Physiksimulation. Für den linken Ärmel ist die vorhandene Beugung um 24 Grad in denselben Ablauf eingebunden.

## Gemessen nach dem erneuten Öffnen

| Probe | Byte lokal | Dreiecke in der Ansicht einschließlich Haare |
| --- | ---: | ---: |
| Ovid.blend | 87.140.619 | 8.092.182 |
| Mensch.blend | 28.918.254 | 1.914.832 |

Beide Fassungen verwenden 169.362 Punkte am Körper vor der abschließenden Glättung. Pro Auge sind es 14.136 Punkte. Dazu kommen 2.200 Brauenhaare, 173 Wimpern, 7.754 Schläfenhaare und 16.285 Stoppeln als Kurven. Das sind Werte für die Vorlage, keine Größenangabe für die Spielfassung.

- **Griff.** In den 56 ausgewerteten Bildern keine Überschneidung der sichtbaren Handflächen und Finger mit sich selbst, Griff, Endstücken, Kettengliedern, den getesteten Taschen- und Werkzeugteilen oder Manschetten. Die Abstände der Kuppen zum Griff betragen in der Endpose rund 0,16 mm am Daumen, 0,26 mm am Zeigefinger, 0,27 mm am Mittelfinger, 0,22 mm am Ringfinger und 0,20 mm am kleinen Finger. Gemessen wurde jeweils der kleinste Abstand eines Oberflächenpunkts des letzten Fingerglieds zur Grifffläche.
- **Kopf.** Das Lederpolster hat an 192 Querschnitten rund 0,20 bis 0,21 mm Abstand zur Kopfhaut. Zwischen der unteren Außenkante und der Haut liegen 3,23 bis 3,40 mm. Kein Schnitt der Kopfhaut mit Reif, Innenband oder Kragen in der getesteten Kopfhaltung.
- **Tasche.** In der Tragepose schneiden beide Gürtellager den Gürtel wie beabsichtigt. Das Werkzeug bleibt in eigenen Fächern.
- **Grenzen.** Der Handtest erfasst den sichtbaren Bereich unterhalb 114 cm und die aufgeführten Kontaktpaare zu ganzen Bildzeiten. Er beweist weder korrekte Kontakte zwischen den Bildern noch Kollisionsfreiheit aller Haare, Stiche, Stofflagen, Ketten und Gefäßteile untereinander.

## Eigene Aufnahmen in Originalgröße

Die WebP-Dateien sind verlustfrei aus den eigenen Blender-Bildern übernommen. Die Figuren- und Detailansichten dokumentieren die Passprobe. Das abschließende Porträt zeigt zusätzlich das dunklere Augenweiß unter dem Lid und feinere Hautstruktur im Gesicht. Die Körperansicht zeigt die zur Anprobe gedachte Unterkleidung.

| Ansicht | Pixel | Ansicht | Pixel |
| --- | ---: | --- | ---: |
| [Porträt](bilder/spare-ovid-studie-face.webp) | 1280 × 1280 | [Figur](bilder/spare-ovid-studie-figure.webp) | 1040 × 1770 |
| [Handrücken](bilder/spare-ovid-studie-clasp.webp) | 1080 × 960 | [Daumen](bilder/spare-ovid-studie-thumb.webp) | 648 × 576 |
| [Profil](bilder/spare-ovid-studie-profile.webp) | 630 × 630 | [Oberkörper aus zwei Metern](bilder/spare-ovid-studie-robe.webp) | 684 × 864 |
| [Gewebe](bilder/spare-ovid-studie-braid.webp) | 630 × 630 | [Werkzeug](bilder/spare-ovid-studie-tools.webp) | 672 × 672 |
| [Form ohne Material](bilder/spare-ovid-studie-clay.webp) | 594 × 594 | [Gitternetz](bilder/spare-ovid-studie-wire.webp) | 594 × 594 |
| [Kontrollkörper](bilder/spare-ovid-studie-base.webp) | 546 × 906 | | |
