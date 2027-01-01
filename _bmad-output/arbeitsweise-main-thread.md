# Arbeitsweise: Main-Thread und Fachthreads

Stand 2027-01-01. Interne Kennungen und Maschinendaten stehen nur lokal.

## Rollen

- **Main** bleibt bis zum Ende des Jams offen. Main startet Threads, sammelt Ergebnisse, löst Widersprüche und hält den Stand in `main-status.md` fest.
- **Fachthreads mit dem User** klären je ein Thema. Der User diskutiert dort direkt und entscheidet, wann es fertig ist.
- **Arbeitsthreads ohne User** (vor allem Implementierung) steuert und schließt Main selbst.
- **Subagents** arbeiten einem Thread zu, zum Beispiel mehrere Gemini-Modelle für unabhängige Vorschläge.

## Übergabe

1. Main startet den Thread mit Ziel, Grenzen und nötigen Dateien.
2. Der Thread zeigt dem User erste Entwürfe oder stellt seine erste Frage.
3. Der User sagt im Thread sinngemäß: "Gib die Infos an Main."
4. Der Thread schickt Main eine Übergabe: Entscheidungen, Dateipfade, offene Punkte, benutzte KI-Werkzeuge, fremde Assets mit Lizenz.
5. Main prüft die Dateien, trägt den Stand ein, committet und settelt den Thread.

Ohne Freigabe des Users gilt ein Fachthread nicht als fertig.

## Dateien

- Jeder Fachthread schreibt nur in seinen eigenen Ordner unter `_bmad-output/`. Main committet und pusht.
- Threads mit Code arbeiten in einem eigenen Worktree und Branch.
- Jeder Thread führt in seinem Ordner eine Datei `ki-und-assets.md`. Main überträgt sie in `ki-und-assets-protokoll.md`.

## Kontrolle

Übergaben wecken Main sofort. Zusätzlich schaut Main stündlich nach neuen Antworten sowie fertigen, hängenden und fehlgeschlagenen Threads.

## Feste Regeln

- `AGENTS.md`, `docs/rules.md` und `docs/rule-changes-2027-01-01.md` gelten in jedem Thread.
- Jedes KI-Werkzeug und jedes fremde Asset wird beim Eintritt ins Projekt notiert.
- Das Repo ist öffentlich. Vor jedem Push werden alle ausgehenden Inhalte und Commits auf Geheimnisse und private Daten geprüft.
- Kostenpflichtige Dienste, neue Konten und Installationen nur mit Freigabe des Users.
