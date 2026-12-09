<!-- ui: menu.view -->
<!-- order: 4 -->
# Menü Ansicht

Das Menü Ansicht bestimmt, was Sie sehen: welche Leisten und Bereiche angezeigt werden, wie das aktive Dokument dargestellt wird und ob PN-Qt hell oder dunkel aussieht. Es enthält auch die Befehle für Lesezeichen und Faltung, mit denen Sie sich in einer langen Datei zurechtfinden. Die Anzeigebefehle ändern nur das aktive Fenster; **Extras > Optionen > Allgemein > Standardwerte** legt sie für neue Fenster fest.

![Das Menü Ansicht](../images/menus/view.png)

<!-- ui: menu.view.windows -->
<!-- id: view.toolbar, view.statusBar, view.windows.project, view.windows.textClips, view.windows.findResults, view.windows.tags, view.windows.scripts, view.windows.fileBrowser, view.windows.openFiles, view.currentEditor -->
### Leisten und Bereiche
**Symbolleiste** und **Statusleiste** blenden die beiden Leisten ein oder aus; **Extras > Symbolleiste anpassen** wählt die Schaltflächen. **Fenster** listet die andockbaren Bereiche auf, die Sie jeweils an jedem Rand andocken, mit anderen als Registerkarten stapeln oder frei schweben lassen können: [Projekt](../panes/projects.md) (Alt+F6), [Textbausteine](../panes/text-clips.md) (Alt+F7), [Suchergebnisse](../panes/find-results.md) (Alt+F8), [Tags](../panes/tags.md) (Alt+F9), [Skripte](../panes/scripts.md) (Alt+F10), [Dateibrowser](../panes/file-browser.md) und [Geöffnete Dateien](../panes/open-files.md). **Aktueller Editor** (Umschalt+Esc) bringt den Tastaturfokus nach der Arbeit in einem Bereich zurück ins Dokument.

<!-- id: view.output, view.individualOutput -->
### Ausgabe
**Ausgabe** (F8) blendet den [Bereich Ausgabe](../panes/output.md) ein oder aus, in dem Werkzeuge anzeigen, was sie ausgeben; ein Doppelklick auf eine Fehlermeldung dort springt zu ihrer Zeile. **Ausgabe pro Fenster** (Umschalt+F8) zeigt unter dem Text des aktiven Fensters dessen eigenen Ausgabebereich, für Werkzeuge, die in dieses Fenster schreiben.

<!-- id: view.focusMode -->
### Fokusmodus
**Fokusmodus** (Strg+Umschalt+F11) füllt den Bildschirm mit Ihren Dokumenten, ohne Fensterrahmen, Menüs und Leisten. Drücken Sie Alt oder bewegen Sie die Maus an den oberen Rand, um an das Menü zu kommen; Esc stellt alles wieder her, wie es war.

<!-- id: view.eolMarkers, view.lineNumbers, view.whitespace, view.syntaxHighlighting, view.wordWrap, view.minimap, view.zoomIn, view.zoomOut -->
### Wie das Dokument angezeigt wird
**Zeilennummern** zeigt links die Nummern, **Leerraum markieren** macht Leerzeichen und Tabulatoren als Punkte und Pfeile sichtbar, und **Zeilenende-Markierungen** zeigt die Zeilenenden als kleine Kennzeichen CR, LF oder CRLF. **Syntaxhervorhebung** schaltet die Farben des Dokumentschemas ein oder aus (Dateien über 32 MB werden ohne sie geöffnet), und **Zeilenumbruch** bricht lange Zeilen am Fensterrand um, statt seitlich zu scrollen. **Minimap** fügt am rechten Rand eine kleine Übersicht der ganzen Datei hinzu, mit dem sichtbaren Teil schattiert; klicken oder ziehen Sie darin, um zu scrollen (Dateien über 32 MB und Dateien, die kein Text sind, werden ohne sie geöffnet). **Vergrößern** (Strg++) und **Verkleinern** (Strg+-) machen den Text größer oder kleiner.

<!-- id: view.follow -->
### Datei verfolgen
**Datei verfolgen** (Strg+Umschalt+F12) zeigt die aktive Datei live, während sie wächst, wie `tail -f`: Neue Zeilen erscheinen unten, leuchten auf und verblassen, und das Fenster scrollt mit, solange Sie am Ende sind. Während des Verfolgens ist das Dokument schreibgeschützt; der Befehl noch einmal lädt die ganze Datei zum Bearbeiten. Mehr unter [Logdateien und Änderungen verfolgen](../guides/follow-mode.md).

<!-- id: view.byteView -->
### Byte-Ansicht
**Byte-Ansicht** zeigt unter dem Text die Bytes der Datei, so wie sie in ihrer Kodierung auf der Platte stehen: Offset, Hex-Bytes und Zeichen. Sie folgt dem Cursor und der Auswahl im Text und umgekehrt wo Sie auch Bytes überschreiben können, und färbt, was man im Text nicht sieht, etwa eine Byte-Order-Mark, geschützte Leerzeichen, Zeichen ohne Breite und ungültige Bytes. Mehr unter [Die Bytes ansehen](../guides/byte-view.md).

<!-- id: view.bookmarks.toggle, view.bookmarks.next, view.bookmarks.previous, view.bookmarks.clear -->
### Lesezeichen
**Lesezeichen umschalten** (Strg+F2) setzt oder entfernt ein Lesezeichen in der Zeile mit dem Cursor, **Nächstes Lesezeichen** (F2) und **Vorheriges Lesezeichen** (Umschalt+F2) springen zwischen den Lesezeichen des Dokuments, und **Alle Lesezeichen löschen** entfernt sie alle. Für nummerierte Lesezeichen drücken Sie Strg+K und eine Ziffer, um eines zu setzen, und Strg+Q und die Ziffer, um dorthin zurückzuspringen.

<!-- ui: menu.view.folding -->
<!-- id: view.folding.toggle, view.folding.collapseAll, view.folding.expandAll -->
### Faltung
Faltung versteckt einen Block, etwa einen Funktionsrumpf, hinter seiner ersten Zeile. **Faltung umschalten** (Strg+*) faltet den Block am Cursor ein oder aus, **Alle Faltungen einklappen** (Strg+Alt+-) faltet jeden Block für einen schnellen Überblick ein, und **Alle Faltungen ausklappen** (Strg+Alt++) öffnet sie alle wieder. Die Markierungen am linken Rand tun dasselbe mit der Maus.

<!-- ui: menu.schemes, menu.view.nightmode -->
<!-- id: view.nightMode.system, view.nightMode.light, view.nightMode.night, view.nightMode.toggle -->
### Schema und Nachtmodus
**Schema ändern** listet alle Sprachen auf; wählen Sie eine, um das aktive Dokument als diese Sprache hervorzuheben, etwa wenn eine Datei eine ungewöhnliche Endung hat. **Nachtmodus > System folgen** verwendet die dunkle Darstellung, wann immer Ihr Desktop es tut, **Hell** und **Nacht** legen eine Darstellung fest, und **Nachtmodus umschalten** (Strg+Alt+N) wechselt zwischen ihnen. Beides wird unter [Schemata und Designs](../guides/schemes-and-themes.md) erklärt.
