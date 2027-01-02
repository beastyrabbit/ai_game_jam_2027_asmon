# Post Relief · Werkstatt und Schrein, zweite Probe

In elf Jahren ohne Ablösung hat die Besatzung einen Teil von Orisune zum Reparaturplatz umgerüstet. Ein Ring ist eingespannt, ein Schlüssel fehlt am Brett. Der Nachbarplatz zeigt, welchen Wert Instandhaltung für den Cult of the First Engine hat. Ein zweiter Lagerring fasst die beiden Marken. Die goldene Naht hält die gebrochene Marke zusammen. Auf den Gesuchen stehen unter anderem „Mend my kit“, „For relief“ und „Year eleven“.

**Zur Überarbeitung zurückgegeben.** Der [Raumplan](../spieldetails/raeume.md) und die Spielszene bleiben unverändert. [Übergabe und Nachbau](uebergabe.md) · [Erste Probe und Fotostudie](werkstatt.md) · [Quellen und KI](ki-und-assets.md#werkstatt-und-schrein--zweite-probe)

## Ergebnis der Prüfung

Die Prüfung gab diese Fassung zurück. Am Schraubstock waren die Lackkanten eckig, die Knöpfe facettiert und die Späne zu gleichmäßig. Die Schraubendreher hatten keine brauchbaren Spitzen. Das Tuch durchdrang die Kante. Die Flammen zeigten horizontale Ringe, die Gesuche ähnliche Schreibspuren. Die goldene Naht lag vor der Marke. Putzschollen und spitze Körner wirkten lose aufgesetzt. Eine unbeschädigte Bodenleiste überspannte den Bruch.

[Überarbeitung mit Einzelvergleich, Fotoquellen und Aufnahmen](werkstatt-03.md). Die vollständige zweite Bildreihe, die zugehörigen Quellen und der ausführliche Vergleich bleiben lokal gesichert.

## Licht und Rückprüfung

Die 21 Kerzen teilen sich in 16 brennende und fünf erloschene auf. Jedes der 16 Feuer umschließt genau ein Punktlicht. Ein Flächenlicht von 1,79 × 0,154 m sitzt 13,5 mm unter dem Glas der Bankleuchte. Das Leuchten der Oberfläche bestimmt, wie hell man die Flamme oder das Glas sieht. Die getrennten Leuchten sorgen für den gezielten Lichteinfall auf Nachbarflächen. Cycles kann zusätzlich Licht von leuchtenden Oberflächen aufnehmen.

Im Vergleich mit der Kontrollaufnahme steigt die Helligkeit an der Werkzeugwand von 34,4 auf 98,3, bei den Kerzen von 47,1 auf 63,9 und auf dem Boden von 59,5 auf 60,9. Ausschnitte und Gewichtung wie in der [ersten Probe](werkstatt.md#prüfung). Sonne, Waldlicht, Belichtung und leuchtende Oberflächen bleiben gleich. Die 17 Positionen sind in allen drei Stufen identisch. Als Gegenprobe wurden in lokalen Kopien ein Licht entfernt, zwei Lichter an denselben Docht gesetzt und den hellen Gesuchen dasselbe Schriftfeld gegeben. Die Prüfung hat jede der drei fehlerhaften Kopien abgewiesen. Sie stehen in der Begleitdatei in Metern. Die FBX enthalten die Formen in Zentimetern. Das Anlegen der Lichter in Unreal und der Test im Spiel stehen aus.

## Formen, Karten und Größe

Die lokale Hochfassung hat 9.720.168 Dreiecke und belegt 95.053.977 Bytes. Die beiden großflächigen Höhenfelder enthalten je 4096 × 4096 Proben. Die Netzabstände der Nahstufe sinken am Wandbruch auf rund 4,5 mm. Die mittlere und ferne Stufe vereinfachen das Relief. Die [Messwerte](messwerte-werkstatt-02.json) zeigen je Gruppe die Bytes vor und nach Deflate.

| Stufe | Dreiecke | FBX in Bytes | Form im Packtest in Bytes | Materialplätze mit eigenem Namen |
|---|---:|---:|---:|---:|
| Nah | 483.876 | 13.050.828 | 1.736.878 | 42 |
| Mittel | 180.256 | 5.866.364 | 968.851 | 42 |
| Fern | 78.052 | 2.603.676 | 474.554 | 40 |

Nach dem Rücklesen stimmen alle sieben Teile, die Dreieckszahlen und die Materialzuordnungen je Stufe. Die Prüfung umfasst die Auflösung und Kanäle aller belegten Karten, alle zwölf getrennten Schriftfelder, beide Tuchseiten und den Sitz der Leuchten. Die auf Meter zurückgerechneten UV-Flächen liegen zwischen 28,24 und 110,09 Prozent der zugehörigen Dreiecksflächen. Kein Dreieck kollabiert in der Textur. Der Flächenvergleich allein schließt eine Verzerrung in eine einzelne Richtung nicht aus.

Zwölf Kartensätze für 42 Werkstoffe in der Nahstufe. Wand und Boden haben je 2048 Pixel Kantenlänge. Holz, Stahl, Flicken und Gesuche haben je 1024, Gewebe, Lappen, Guss, Schmiedestahl, Ruß und Feinkorn je 512. Verwandte Kleinteile teilen Grundkarten mit unterschiedlichen Materialwerten. Neu sind eigene Karten für Guss samt Metallanteil, Schmiedestahl, Gesuche und Ruß. In der ACTR-Karte sind Abschattung, Krümmung und relative Dicke aus dem Höhenfeld abgeleitet, der vierte Kanal enthält die Rauheit. Die Metallmaske am Guss wird linear gelesen.

Die lokalen Spielquellen belegen 92.576.123 Bytes. Das **Testarchiv misst 37.210.354 Bytes**. Darin entfallen 34.015.646 Bytes auf Bilder und 3.194.708 auf die drei Netze samt Zuordnungen und Archivverwaltung. Wie bei der ersten Probe enthält es die Verkleinerungen bis 1 × 1, BC1 für Farbe und Metallanteil, BC5 für Normalen, BC3 für ACTR sowie kompakte Positions-, Flächen- und Materialdaten. Es setzt neu berechnete Normalen und Tangenten voraus. Das ist eine lokale Schätzung ohne Unreal-Paket, Kollisionsdaten und Leistungsnachweis.

| Annahme für je einen gleich großen Satz neuer Formen pro Bereich | Sechs Räume | Mit Schleuse, Schacht und Höhle |
|---|---:|---:|
| Alle zwölf Kartensätze übergreifend genutzt | 53,18 MB | 62,77 MB |
| Zusätzlich je weiterem Bereich eigene Karten wie Flicken und Lappen | 69,48 MB | 88,85 MB |
| Je Bereich alle Karten neu | 223,26 MB | 334,89 MB |

Die mittlere Rechnung lässt nur 1,15 MB vom Richtwert von 90 MB übrig. Die [ergänzte Rechnung](weltgroesse.md) berücksichtigt auch das Landedeck und die Außenanlagen. Für die spätere Planung sollten die zwölf Gesuche und die Gusskarten nur einmal ins Paket kommen. Mehrere Räume können dieselben Bohlen, Beschläge und Steinfelder mit abweichenden Reparaturen nutzen. Wie weit das reicht, entscheidet ein gepackter Spieltest.
