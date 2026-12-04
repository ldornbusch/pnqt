<!-- order: 1 -->
# Projekte, Projektgruppen und magische Ordner

Ein **Projekt** ist eine Liste von Dateien, die zusammengehören: die Quelltexte eines Programms, die Kapitel eines Buchs, eine Website. Es verschiebt oder kopiert nichts; es merkt sich nur, wo die Dateien liegen, damit Sie sie gemeinsam öffnen, durchsuchen und Werkzeuge darauf anwenden können.

## Die drei Bausteine

| | Was es ist | Datei |
|---|---|---|
| **Projekt** | Dateien und Ordner, die Sie von Hand hinzufügen, in Ihrer eigenen Reihenfolge | `name.pnproj` |
| **Projektgruppe** | Mehrere gemeinsam geöffnete Projekte (PN nennt das auch *Arbeitsbereich*) | `name.ppg` |
| **Magischer Ordner** | Ein Ordner in einem Projekt, der immer zeigt, was auf der Festplatte liegt | Teil der `.pnproj` |

Der [Bereich Projekte](../panes/projects.md) (**Ansicht > Fenster > Projekt**, Alt+F6) zeigt oben die Gruppe, darunter ihre Projekte und deren Ordner und Dateien.

## Projekt oder magischer Ordner?

Nehmen Sie normale Ordner, wenn Sie die Dateien selbst auswählen möchten: Im Projekt ist nur, was Sie hinzufügen. Nehmen Sie einen magischen Ordner, wenn das Projekt einfach „alles in diesem Verzeichnis“ ist. Neue Dateien auf der Festplatte erscheinen von selbst, gelöschte verschwinden; Filter bestimmen, welche Dateien sichtbar sind (zum Beispiel `*.cpp;*.h`), und Ordner wie `.git` bleiben außen vor. Sie können beides in einem Projekt mischen.

## Anleitung: ein Projekt für einen vorhandenen Quelltextordner

1. Wählen Sie **Datei > Neu > Projekt**. Wählen Sie **Leeres Projekt**, geben Sie einen Namen ein und wählen Sie den Ordner mit Ihren Quelltexten.
2. Kreuzen Sie **Die Dateien des Ordners anzeigen (als Magischer Ordner)** an und klicken Sie auf **OK**. Das neue Projekt erscheint im Bereich **Projekte** mit allen Dateien des Ordners.
3. Klicken Sie mit der rechten Maustaste auf den magischen Ordner, wählen Sie **Eigenschaften** und setzen Sie den Filter auf `*.c;*.h`, um alles andere auszublenden.
4. Ein Doppelklick auf eine Datei öffnet sie. **Suchen > In Dateien suchen** mit **Suchen in** auf **Aktuelles Projekt** durchsucht jetzt nur das Projekt.
5. **Datei > Arbeitsbereich speichern unter** speichert die Projektgruppe, sodass **Datei > Arbeitsbereich öffnen...** (oder der nächste Start) alle ihre Projekte zurückbringt.

## Beispiel: eine Gruppe mit zwei Projekten

```
Project Group "Website"          website.ppg
├── Project "Frontend"           frontend/frontend.pnproj
│   └── Magic folder "src"       *.html;*.css;*.js
└── Project "Tools"              tools/tools.pnproj
    ├── build.sh                 (added by hand)
    └── deploy.sh                (added by hand)
```

Die Gruppendatei listet nur die beiden Projekte auf; jedes Projekt steht in seiner eigenen `.pnproj` neben seinen Dateien. Pfade werden relativ zur Projektdatei gespeichert, sodass der Ordner verschoben oder weitergegeben werden kann.

## Gut zu wissen

Das aktive Projekt (im Bereich fett; Rechtsklick darauf und **Als aktives Projekt festlegen**) ist dasjenige, das Projektwerkzeuge und Suchen in **Aktuelles Projekt** verwenden. **Entfernen** nimmt eine Datei aus dem Projekt und lässt sie auf der Festplatte; **Löschen** verschiebt die Datei selbst in den Papierkorb.

Geöffnete Projekte kommen beim nächsten Start zurück, genau wie die geöffneten Dokumente. Projekte und Gruppen aus Programmer's Notepad öffnen sich unverändert, da PN-Qt dieselben Dateien verwendet. Werkzeuge lassen sich unter **Extras > Optionen > Werkzeuge > Projektwerkzeuge** auf eine Projektart beschränken.
