# Grok-Test

Stand 1. Januar 2027. Ehrlicher Vergleich, kein Lob.

Die Brutmutter ist inzwischen gewählt: helle Gottesanbeterin, acht Beine, leuchtender Brutleib. Die sechs Bilder hier sind nur Stilvergleich. Für The Toll blieb kein Bildplatz. The Toll wäre ein uralter Dickhäuter mit Kühlergrills und Scheinwerfern in der Haut, einer leuchtet noch. Siehe `story/hauptquests.md` H4 und `spieldetails/game-design.md` Minibosse.

## Test 1 · Monsterbilder

Urteil: Für schnelle Stimmungsbilder brauchbar. Für feste Vorlagen und 3D-Ansichten zu ungenau.

Aufwand: sechs Bilder in wenigen Minuten. Ein Fehlversuch mit falschem Dateiformat, danach ohne neuen Text.

Bilder:

- [Entwurf 1](bilder/brutmutter-01.webp)
- [Entwurf 2](bilder/brutmutter-02.webp)
- [Entwurf 3](bilder/brutmutter-03.webp)
- [Entwurf 4](bilder/brutmutter-04.webp)
- [Seite zu Entwurf 2](bilder/brutmutter-02-seite.webp)
- [Hinten zu Entwurf 2](bilder/brutmutter-02-hinten.webp)

Was gut ging: Neststimmung, Größe gegen den Soldaten, große Greifer, vier klar verschiedene Körper.

Was schlecht ging: Die Seite ist keine echte Seitenansicht und baut die Figur um. Hinten bleiben Greifer und Eier besser, der Körper trotzdem anders. Auflösung 1280 × 720. Der Soldat trifft die Rüstung nur ungefähr. Entwurf 1 erinnert an bekannte Alien-Formen.

Gegen GPT Image 2.6: Unser bisheriger Weg hält Stil und Vorlagen besser, besonders bei Modellbögen. Grok Imagine ist schneller bei einem einzelnen düsteren Bild, folgt Referenzbildern aber schlechter.

Gegen GPT Astra und Gemini Neon: Die beiden haben hier keine Bilder erzeugt. Astra hat bisher die Concept Art geführt. Grok Imagine ersetzt das nicht.

Einsatz: höchstens grobe Stimmung. Nicht für freigegebene Figuren und nicht für 3D-Vorlagen.

## Test 2 · 3D-Modell

Urteil: Der Versuch bleibt hinter dem bisherigen Läufer und klar hinter dem Stand 2027. Die Vorlage ist ein steinerner Käferkopf mit geteiltem Panzer, Bernsteinkern, Fächerfühlern und Hauern. Das neue Teil ist ein Kasten aus Platten.

Aufwand: zwei Bauversuche in Blender, ohne Bildschirm, mit wenig Rechenzeit. Arbeitsmodell 87 268 Dreiecke, Spielmodell 18 000 Dreiecke. Beim Zusammenfügen des Spielmodells blieb nur das erste Material übrig.

Vergleich, gleiches neutrales Licht, Farbe und Grau. Beide Köpfe von vorn schräg:

- [Neu, Arbeitsmodell, Farbe](3d/bilder/neu-hoch-farbe.webp)
- [Neu, Arbeitsmodell, grau](3d/bilder/neu-hoch-grau.webp)
- [Neu, Spielmodell, Farbe](3d/bilder/neu-spiel-farbe.webp)
- [Neu, Spielmodell, grau](3d/bilder/neu-spiel-grau.webp)
- [Bisher, Farbe](3d/bilder/alt-farbe.webp)
- [Bisher, grau](3d/bilder/alt-grau.webp)

Das neue Teil trifft die Silhouette nicht. Platten sitzen lose, Fühler und Hauer wirken aufgesetzt. Das Spielmodell ist zusätzlich fast einfarbig dunkel. Der bisherige Kopf hat schon die richtige Silhouette, Augen, Panzerkanten und bemalte Risse. Auch der bisherige Stand ist dem User noch zu alt. Der neue Versuch ist schlechter.

Gegen GPT Astra: Astra hat den bisherigen Läufer gebaut. Dieser Test kommt da nicht heran.

Einsatz: Grok 4.7 nicht als Hauptweg für Spielmodelle. Höchstens für ein grobes Hilfsskript, danach muss ein Mensch oder das bisherige 3D-Modell nacharbeiten.

## Test 3 · Programmieren

Urteil: Als Gegenleser brauchbar, aber nicht fehlerfrei. Die erste Lesart der Uhr war falsch. Nach der Prüfung am Engine-Quellcode bleiben zwei echte Funde. Kompiliert wurde hier nicht.

Aufwand: Commit 24ce398 gelesen, Engine-Stellen einzeln nachgeschlagen.

Sichere Funde, Details in [codepruefung.md](codepruefung.md):

1. Spieler können im fahrenden Räumschild stecken bleiben, wenn der seitliche Teleport scheitert.
2. Die Luke kann Figuren einschließen, wenn die Kollision in der Endlage angeht.

Die Uhrzeiger drehen um die lokale Z-Achse. Das ist kein Fehler.

Gegen Gemini Neon: Neon schreibt den Spielcode. Diese Prüfung hat Neon nicht ersetzt, nur gegengelesen.

Gegen GPT Astra: Astra ist bei uns die Gegenprüfung. Grok 4.7 kann dieselbe Art Prüfung, mit Datei, Zeile und Engine-Beleg. Eine falsche Erstlesart muss man selbst nachprüfen.

Einsatz: Gegenlesen von Unreal-Code, mit zweiter Prüfung. Nicht ungeprüft als einziger Programmierer für den Kern.

## Rechte

Keine Rechtsberatung. Originalquellen:

- Verbraucher: [Terms of Service](https://spacexsi.com/legal/terms-of-service), Stand 27. Oktober 2026. Zwischen Nutzer und SpaceXSI behält man die Rechte am Output. Kommerzielle Nutzung steht in der [Consumer FAQ](https://spacexsi.com/legal/faq): Bilder dürfen kommerziell genutzt werden. Namensnennung laut [Brand Guidelines](https://spacexsi.com/legal/brand-guidelines): „Created with Grok“.
- Geschäftskunden und API: [Enterprise Terms](https://spacexsi.com/legal/terms-of-service-enterprise). Der Kunde besitzt den Output.
- EU: In den Verbraucherbedingungen gelten für Europa eigene Abschnitte, irisches Recht und irische Gerichte. Datenschutz: [Europe Privacy Policy Addendum](https://spacexsi.com/legal/europe-privacy-policy-addendum). Daten liegen in den USA.
- Unser Weg: vorhandener CLIProxyAPI-Zugang. Welcher Vertrag dahinterliegt, steht nicht in diesem Test. Es gelten die Bedingungen des dahinterliegenden Kontos. Öffentliches Spiel mit Preisgeld und späterem Verkauf ist nach den genannten Texten zur Output-Nutzung erlaubt, mit Namensnennung und ohne fremde Rechte im Bild. Jam-Pflicht bleibt: Werkzeug und Nutzung offenlegen.

## Grok 5

Laut [Introducing Grok 5](https://spacexsi.com/news/grok-5) seit 31. Dezember 2026 nur als Beta mit Bewerbung. In der Modellauswahl dieses Laufs taucht Grok 5 nicht auf. Keine Bewerbung, keine Anmeldung.

## Wofür Grok hier taugt

Am meisten für Gegenlesen und kurze Prüfungen, mit eigener Nachkontrolle. Bilder nur als grobe Stimmung. 3D in diesem Test nicht.
