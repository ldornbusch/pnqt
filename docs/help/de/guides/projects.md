<!-- ui: dock.projects -->
<!-- order: 1 -->
# Projekte, Projektgruppen und magische Ordner

Ein **Projekt** ist eine Liste von Dateien, die zusammengehören: die Quellen eines Programms, die Kapitel eines Buchs, eine Website. Es verschiebt oder kopiert nichts; es merkt sich nur, wo die Dateien liegen, damit Sie sie gemeinsam öffnen, durchsuchen und mit Werkzeugen bearbeiten können. PN-Qt liest und schreibt die Dateien von PN selbst, Projekte aus Programmer's Notepad 2.4 funktionieren also unverändert.

## Die drei Begriffe

| | Was es ist | Datei |
|---|---|---|
| **Projekt** (Project) | Dateien und Ordner, die Sie von Hand hinzufügen, in Ihrer eigenen Reihenfolge | `name.pnproj` |
| **Projektgruppe** (Project Group) | Mehrere Projekte, die zusammen geöffnet sind (PN nennt das auch *Workspace*) | `name.ppg` |
| **Magischer Ordner** (Magic Folder) | Ein Ordner in einem Projekt, der immer zeigt, was auf der Festplatte liegt | Teil der `.pnproj` |

Das **Fenster Projects** (View > Windows > Projects, Alt+F6) zeigt oben die Gruppe, darunter ihre Projekte und deren Ordner und Dateien.

## Projekt oder magischer Ordner?

- Nehmen Sie **normale Ordner**, wenn Sie die Dateien selbst auswählen wollen: Im Projekt ist nur, was Sie hinzufügen.
- Nehmen Sie einen **magischen Ordner**, wenn das Projekt einfach „alles in diesem Verzeichnis“ ist. Neue Dateien auf der Festplatte erscheinen von selbst, gelöschte verschwinden. Filter bestimmen, welche Dateien erscheinen (zum Beispiel `*.cpp;*.h`), und Ordner wie `.git` bleiben draußen.

Beides lässt sich in einem Projekt mischen.

## Anleitung: ein Projekt für einen vorhandenen Quellordner

1. **File > New > Project.** Wählen Sie *Empty Project*, geben Sie einen Namen ein und wählen Sie den Ordner mit Ihren Quellen.
2. Haken Sie **Show the folder's files (as a Magic Folder)** an und klicken Sie OK. Das neue Projekt erscheint im Fenster Projects mit allen Dateien des Ordners.
3. Rechtsklick auf den magischen Ordner > **Properties**, und setzen Sie den Filter auf `*.c;*.h`, um alles andere auszublenden.
4. Ein Doppelklick öffnet eine Datei. Search > Find in Files mit *Find where: Current project* durchsucht jetzt nur das Projekt.
5. **File > Save Workspace As** speichert die Projektgruppe, sodass **File > Open Workspace** (oder der nächste Start) alle ihre Projekte zurückbringt.

## Beispiel: eine Gruppe mit zwei Projekten

```
Project Group "Website"          website.ppg
├── Project "Frontend"           frontend/frontend.pnproj
│   └── Magic folder "src"       *.html;*.css;*.js
└── Project "Tools"              tools/tools.pnproj
    ├── build.sh                 (von Hand hinzugefügt)
    └── deploy.sh                (von Hand hinzugefügt)
```

Die Gruppendatei listet nur die beiden Projekte; jedes Projekt steht in seiner eigenen `.pnproj` neben seinen Dateien. Pfade werden relativ zur Projektdatei gespeichert, der Ordner lässt sich also verschieben oder weitergeben.

## Gut zu wissen

- Das **aktive Projekt** (fett im Fenster; Rechtsklick > Set Active Project) ist das, das Projektwerkzeuge und die Suche *Current project* verwenden.
- **Remove** nimmt eine Datei aus dem Projekt und lässt sie auf der Festplatte; **Delete** verschiebt die Datei selbst in den Papierkorb.
- Offene Projekte kommen beim nächsten Start zurück, wie die offenen Dokumente.
- Werkzeuge lassen sich auf eine Art von Projekt beschränken: Options > Tools > Project Tools.
