<!-- ui: menu.edit -->
<!-- order: 2 -->
# Menü Bearbeiten

Das Menü Bearbeiten ändert den Text des aktiven Dokuments: Zwischenablage und Rückgängig, ganze Zeilen, die Auswahl, Groß- und Kleinschreibung und Kommentare. Die letzte Gruppe hilft Ihnen beim Navigieren und spart Tipparbeit, mit Gehe zu Zeile, Springen zu, Autovervollständigen und Textbausteinen. Die angezeigten Tastenkürzel sind die Voreinstellungen; unter **Extras > Optionen > Allgemein > Tastatur** können Sie sie ändern.

![Das Menü Bearbeiten](../images/menus/edit.png)

<!-- id: edit.undo, edit.redo, edit.cut, edit.copy, edit.paste, edit.copyRtf, edit.clipboardSwap -->
### Rückgängig und Zwischenablage
**Rückgängig** (Strg+Z) nimmt die letzte Änderung zurück und **Wiederholen** (Strg+Y) führt sie erneut aus. **Ausschneiden** (Strg+X) und **Kopieren** (Strg+C) legen die Auswahl in die Zwischenablage, und **Einfügen** (Strg+V) fügt sie am Cursor ein und ersetzt dabei die Auswahl. **Als RTF kopieren** (Strg+Alt+C) kopiert die Auswahl mit Farben und Schriften, sodass die Hervorhebung erhalten bleibt, wenn Sie sie in eine Textverarbeitung oder eine E-Mail einfügen. **Zwischenablage tauschen** (Strg+Umschalt+C) vertauscht die Auswahl mit der Zwischenablage: Die Auswahl kommt in die Zwischenablage, und deren Text tritt an ihre Stelle.

<!-- ui: menu.edit.line -->
<!-- id: edit.line.cut, edit.line.copy, edit.line.delete, edit.line.duplicate, edit.line.transpose, edit.line.moveUp, edit.line.moveDown -->
### Zeile
Die Befehle unter **Zeile** wirken auf die ganze Zeile mit dem Cursor oder auf jede Zeile der Auswahl, Sie müssen die Zeile also nicht erst markieren. **Zeile ausschneiden** (Strg+L) und **Zeile kopieren** (Strg+Umschalt+T) legen sie in die Zwischenablage, und **Zeile löschen** (Strg+Umschalt+L) entfernt sie, ohne die Zwischenablage zu verändern. **Zeile duplizieren** (Strg+D) fügt darunter eine Kopie ein, **Zeilen vertauschen** (Strg+T) tauscht die Zeile mit der darüber, und **Zeile nach oben** und **Zeile nach unten** verschieben sie um eine Zeile.

<!-- ui: menu.edit.selection -->
<!-- id: edit.selection.compressWhitespace, edit.selection.duplicate, edit.selection.stripTrailing, edit.selection.removeBlankLines, edit.selection.joinLines, edit.selection.splitLines -->
### Auswahl
Die Befehle unter **Auswahl** räumen die markierten Zeilen auf, oder das ganze Dokument, wenn nichts markiert ist. **Leerraum komprimieren** macht aus mehreren Leerzeichen und Tabulatoren ein einziges Leerzeichen (die Einrückung bleibt), **Leerzeichen am Zeilenende entfernen** (Alt+Umschalt+W) entfernt Leerzeichen und Tabulatoren am Ende der Zeilen, und **Leerzeilen entfernen** löscht leere Zeilen, auch solche, die nur Leerzeichen oder Tabulatoren enthalten. **Zeilen verbinden** macht aus den markierten Zeilen eine einzige, und **Zeilen teilen** bricht lange Zeilen an Wortgrenzen um, damit sie ins Fenster passen. **Duplizieren** (Alt+D) fügt direkt hinter der Auswahl eine Kopie davon ein.

<!-- id: edit.lowercase, edit.uppercase, edit.selectAll -->
### Groß-/Kleinschreibung und Alles auswählen
**Kleinbuchstaben** (Strg+U) und **Großbuchstaben** (Strg+Umschalt+U) ändern die Schreibweise der Auswahl. **Alles auswählen** (Strg+A) markiert das ganze Dokument.

<!-- ui: menu.edit.comments -->
<!-- id: edit.comments.line, edit.comments.stream, edit.comments.block, edit.comments.uncomment -->
### Kommentare
Die Kommentarzeichen kommen aus dem Schema des Dokuments, bei C++ `//` und `/* */`; hat ein Schema keine, sind diese Befehle ausgegraut. **Kommentare > Zeile** (Strg+.) setzt vor jede markierte Zeile einen Zeilenkommentar, **Stream** schließt die Auswahl in einen Blockkommentar wie `/* ... */` ein, auch mitten in einer Zeile, und **Block** schließt ganze Zeilen ein, wobei die Zeichen in eigenen Zeilen stehen. **Kommentar entfernen** (Strg+,) entfernt Zeilen- oder Blockkommentarzeichen aus der Auswahl.

<!-- id: edit.tabsToSpaces, edit.spacesToTabs -->
### Tabulatoren und Leerzeichen
**Tabulatoren in Leerzeichen umwandeln** ersetzt jeden Tabulator durch Leerzeichen und behält die Spalten bei, mit der Tabulatorbreite des Fensters. **Leerzeichen in Tabulatoren umwandeln** geht den umgekehrten Weg: Leerzeichen in der Einrückung werden zu Tabulatoren, wo sie eine ganze Tabulatorbreite füllen.

<!-- id: edit.goto, edit.jumpTo -->
### Gehe zu Zeile und Springen zu
**Gehe zu Zeile** (Strg+G) springt zu einer Zeilennummer. **Springen zu** (Alt+G) listet die Funktionen, Klassen und anderen Definitionen des Dokuments auf; tippen Sie einen Teil eines Namens und drücken Sie Enter, um dorthin zu gelangen. Die Liste stammt von ctags (**Extras > Optionen > Werkzeuge > Tags**).

<!-- id: nav.back, nav.forward, nav.lastEdit -->
### Rückwärts navigieren, Vorwärts navigieren und Gehe zur letzten Änderung
**Rückwärts navigieren** (Alt+Links oder die Zurück-Taste der Maus) kehrt dorthin zurück, wo die Einfügemarke vor dem letzten Sprung stand, auch wenn das in einem anderen Fenster war; **Vorwärts navigieren** (Alt+Rechts oder die Vorwärts-Taste der Maus) geht wieder in die andere Richtung. Ein Sprung ist alles, was die Einfügemarke um mehr als ein paar Zeilen auf einmal bewegt, etwa Gehe zu Zeile, ein Suchtreffer, ein Klick in den Suchergebnissen, ein Lesezeichen oder ein Fensterwechsel; auch Stellen, an denen Sie Text geändert haben, werden gemerkt, das Wandern mit den Pfeiltasten dagegen nicht. **Gehe zur letzten Änderung** (Strg+Umschalt+Q) springt dorthin, wo zuletzt Text geändert wurde, und ein weiterer Druck zur Änderung davor.

<!-- id: edit.autocomplete, edit.insertClip -->
### Autovervollständigen und Textbausteine
**Autovervollständigen** (Strg+Leertaste) schlägt Ergänzungen für das Wort links vom Cursor vor: Schlüsselwörter der Sprache, Wörter des Dokuments und Tags. **Textbaustein einfügen** (Strg+Alt+Leertaste) setzt den Baustein ein, dessen Kürzel links vom Cursor steht, oder lässt Sie einen aus einer Liste wählen; die Bausteine selbst liegen im [Bereich Textbausteine](../panes/text-clips.md) und werden unter [Textbausteine](../guides/text-clips.md) erklärt.
