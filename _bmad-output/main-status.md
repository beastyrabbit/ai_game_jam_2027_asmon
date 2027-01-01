# Status Main

Stand 2027-01-01 13:47 UTC, Start der spielbezogenen Arbeit: 06:00 UTC.

## Grundlage

- [Originalnachricht des Users](brainstorm-ai-game-jam-2027/grundlage-originalnachricht.md): wörtliche Grundlage des Spiels
- [Brainstorming-Log](brainstorm-ai-game-jam-2027/ideas.md): spätere Entscheidungen. Bei Widersprüchen gilt die neuere Aussage des Users.

## Feste Entscheidungen

- Third-Person-Shooter mit MMO-Gefühl im Geist von Tabula Rasa, eigene Welt und eigene Waffen.
- Das Gameplay muss absolut genial sein, vor allem das Schießen. Direkt danach kommt die Story.
- Einstieg zwischen Präzision und Run and Gun, danach die schwere Waffe.
- Kern der Kirche: Nichts wird mit einer Seele geboren, sie wird durch Dienst verdient. Verfall ist Sünde.
- Beim ersten Erleben nur Hype, beim genauen Hinsehen "oh, uff". Brutalität bleibt implizit.
- Allein komplett durchspielbar, trotzdem spürt man andere Spieler.
- Mehrspieler: echtes MMO mit Server und Client wie bei World of Warcraft, möglichst viele Spieler auf einer Karte, mehr als 40. Dungeons haben eine feste Gruppengröße.
- Die Welt groß denken, für den Jam mit der Befreiung des Gebäudes anfangen.
- Name des Spiels, **vorläufig**: **Down Comes Heaven**. Im Jam-Portal damit noch nichts festlegen.
- Name der Kirche: **Cult of the First Engine**. Gewänder, Symbole und Sprache klar von Warhammer absetzen.
- Erster Planet: Der Kult nennt ihn **Clemency** (Gnade). Sein alter Name **Orisune** steht in den Ruinen der Hochkultur.
- Slogan: **"Why wait for Heaven? Enlist today."** Die Kirche wirbt ernst gemeint wie auf einem Rekrutierungsplakat.
- Bildsprache: gezeichneter Propagandaplakat-Stil mit kräftigen Farben für das ganze Spiel, heroisch mit unterschwelligem Unbehagen. Die Vietnamkrieg-Stimmung gilt nur für die Demo auf dem Dschungelplaneten. Keine einäugigen, albern wirkenden Helme.

## Threads

| Thema | Ordner | Stand |
| --- | --- | --- |
| Slogan | `slogan/` | **Fertig, vom User entschieden** |
| Namensfindung | `name/` | **Fertig**, Kirche und Planet benannt. Der Spielname bleibt vorläufig |
| Spieldetails | `spieldetails/` | In Bewegung schießen ist der Hauptweg, Startwaffe wählbar. Nächste Frage: wie lange man die schwere Waffe hat |
| Concept Art: Titel und Logo | `concept-art-titel/` | Bildsprache bestätigt, Favorit fürs Titelbild ist `gesamt-1.webp`. Beim Logo gefallen dem User Hände mit Flamme, Rangabzeichen mit Kirchenfenster und Wappen. Neustart mit GPT Image 2.6: 20 Logo-Konzepte liegen beim User |
| Wissen zu Bild- und Videogeneratoren | nur lokal | Leitfaden fertig und an Concept Art gegeben |
| Technik und Engine | `technik/` auf Branch `jam/technik` | Der User will ein echtes MMO und zweifelt an Godot. Engine, Server und Kosten werden mit mehreren Modellen neu geprüft |
| 3D-Modelle | | wartet auf Engine und Concept Art |
| Implementierung | | wartet auf Engine und Spieldetails |

## Offen

- Engine, Mehrspieler und Hosting.
- Was passiert, wenn der Spielserver ausfällt? Das Spiel muss allein spielbar und für die Organisatoren prüfbar bleiben.
- Endgültige Teilnahmebedingungen sind noch nicht veröffentlicht.
- Wie offen Gewalt gezeigt werden darf, damit das Spiel streamtauglich bleibt.
- Story: Was ist die Erste Maschine, und gibt es sie noch? Wo stößt der Spieler zuerst auf den Namen Orisune?
- Name: Der User hat am 2027-01-01 bei TMview nach "Down Comes Heaven" gesucht und nichts gefunden. Das ist keine Rechtsberatung. Vor der Anmeldung im Jam-Portal fehlt noch seine endgültige Bestätigung.
- Slogan: keine Markenprüfung, nur kurze Websuche. "Why wait for Heaven" ist der Titel zweier Lieder.
- Satz für die Spielbeschreibung: nur ein Entwurf, siehe `slogan/ergebnis.md`.
- Nicht benutzen, Lizenz schließt die EU aus: MiniMax H3 mit eigenen Modelldateien, Hunyuan3D 2.1.
- Trailer: Propagandaspots zuerst aus eigenen Plakaten in bewegten Ebenen testen.
- Bildmodell: GPT Image 2.6 Sunburst, fest eingestellt, damit der Stil gleich bleibt. Bis zu fünf Referenzbilder möglich. Ein Bild hat höchstens etwa 1,57 Millionen Pixel, für 4K muss vergrößert oder nachgezeichnet werden. Der Titelbild-Favorit ist damit noch nicht neu erzeugt.

## Später: Werkzeuge mit Kosten

Vorgabe des Users: erst mit einfachen Mitteln möglichst weit kommen. Main fragt erst, wenn es ohne eine Lizenz wirklich nicht weitergeht, dann mit Grund und Preis. Gekauft wird nur nach seiner Freigabe.

| To-do | Auslöser | Bis dahin |
| --- | --- | --- |
| Suno, bezahlter Plan | Militärsong und weitere Songs werden gebaut. Der User rechnet fest damit | Eigene oder frei lizenzierte Platzhalter. Keine Gratis-Songs von Suno, die sind nur privat erlaubt |
| Videomodell | Landung oder Marsch im Trailer gehen mit Plakaten und Spielaufnahmen nicht gut genug | Plakate in bewegten Ebenen, Aufnahmen aus dem Spiel |
| 3D-Generator (Tripo oder Meshy) | Engine steht fest und einfache Wege reichen nicht | Blender mit Agent, einfache Modelle |
| Stimmen | Texte der Hauptgeschichte sind fertig | Untertitel |
| Direkter OpenAI-Zugang | Bilder sind auch nach dem Vergrößern zu klein | vorhandener Zugang |
