<!-- ui: menu.edit -->
<!-- order: 2 -->
# Menü Edit (Bearbeiten)

Bearbeitungsbefehle für das aktive Dokument. Die Tasten sind die Voreinstellungen; Tools > Options > Keyboard ändert sie.

<!-- id: edit.undo -->
### Undo (Rückgängig)
Nimmt die letzte Änderung zurück (Strg+Z).

<!-- id: edit.redo -->
### Redo (Wiederholen)
Führt erneut aus, was Undo zurückgenommen hat (Strg+Y).

<!-- id: edit.cut -->
### Cut (Ausschneiden)
Verschiebt die Auswahl in die Zwischenablage (Strg+X).

<!-- id: edit.copy -->
### Copy (Kopieren)
Kopiert die Auswahl in die Zwischenablage (Strg+C).

<!-- id: edit.copyRtf -->
### Copy as RTF (Als RTF kopieren)
Kopiert die Auswahl mit Farben und Schriften als RTF und HTML (Strg+Alt+C). In einer Textverarbeitung oder E-Mail eingefügt, bleibt die Hervorhebung erhalten.

<!-- id: edit.paste -->
### Paste (Einfügen)
Fügt die Zwischenablage an der Schreibmarke ein und ersetzt die Auswahl (Strg+V).

<!-- id: edit.clipboardSwap -->
### Clipboard Swap (Zwischenablage tauschen)
Tauscht die Auswahl mit der Zwischenablage: Die Auswahl kommt in die Zwischenablage, deren Text an ihre Stelle (Strg+Umschalt+C).

<!-- ui: menu.edit.line -->
## Line (Zeile)

Befehle für die Zeile mit der Schreibmarke (oder jede Zeile der Auswahl).

<!-- id: edit.line.cut -->
### Cut Line (Zeile ausschneiden)
Verschiebt die ganze Zeile in die Zwischenablage (Strg+L).

<!-- id: edit.line.copy -->
### Copy Line (Zeile kopieren)
Kopiert die ganze Zeile in die Zwischenablage (Strg+Umschalt+T).

<!-- id: edit.line.delete -->
### Delete Line (Zeile löschen)
Löscht die ganze Zeile, ohne die Zwischenablage zu ändern (Strg+Umschalt+L).

<!-- id: edit.line.duplicate -->
### Duplicate Line (Zeile verdoppeln)
Fügt eine Kopie der Zeile darunter ein (Strg+D).

<!-- id: edit.line.transpose -->
### Transpose Lines (Zeilen vertauschen)
Vertauscht die Zeile mit der darüber (Strg+T).

<!-- id: edit.line.moveUp -->
### Move Line Up (Zeile nach oben)
Schiebt die Zeile (oder die ausgewählten Zeilen) eine Zeile nach oben.

<!-- id: edit.line.moveDown -->
### Move Line Down (Zeile nach unten)
Schiebt die Zeile (oder die ausgewählten Zeilen) eine Zeile nach unten.

<!-- ui: menu.edit.selection -->
## Selection (Auswahl)

Befehle, die die ausgewählten Zeilen ändern; ohne Auswahl wirken sie auf das ganze Dokument.

<!-- id: edit.selection.compressWhitespace -->
### Compress Whitespace (Leerraum verdichten)
Macht aus jeder Folge von Leerzeichen und Tabs ein einzelnes Leerzeichen; die Einrückung bleibt.

<!-- id: edit.selection.duplicate -->
### Duplicate (Verdoppeln)
Fügt eine Kopie der Auswahl direkt dahinter ein (Alt+D).

<!-- id: edit.selection.stripTrailing -->
### Strip Trailing Blanks (Leerzeichen am Zeilenende entfernen)
Entfernt Leerzeichen und Tabs am Ende der Zeilen (Alt+Umschalt+W).

<!-- id: edit.selection.removeBlankLines -->
### Remove Blank Lines (Leerzeilen entfernen)
Löscht leere Zeilen, auch solche mit nur Leerzeichen oder Tabs.

<!-- id: edit.selection.joinLines -->
### Join Lines (Zeilen verbinden)
Verbindet die ausgewählten Zeilen zu einer Zeile.

<!-- id: edit.selection.splitLines -->
### Split Lines (Zeilen umbrechen)
Bricht lange Zeilen an Wortgrenzen um, sodass sie in die Fensterbreite passen.

## Groß- und Kleinschreibung, Auswahl

<!-- id: edit.lowercase -->
### Lowercase (Kleinbuchstaben)
Setzt die Auswahl in Kleinbuchstaben (Strg+U).

<!-- id: edit.uppercase -->
### Uppercase (Großbuchstaben)
Setzt die Auswahl in Großbuchstaben (Strg+Umschalt+U).

<!-- id: edit.selectAll -->
### Select All (Alles auswählen)
Wählt das ganze Dokument aus (Strg+A).

<!-- ui: menu.edit.comments -->
## Comments (Kommentare)

Die Kommentarzeichen kommen aus dem Schema des Dokuments (bei C++ `//` und `/* */`). Hat ein Schema keine, sind diese Befehle ausgegraut.

<!-- id: edit.comments.line -->
### Line (Zeilenkommentar)
Setzt ein Zeilenkommentarzeichen vor jede ausgewählte Zeile (Strg+.).

<!-- id: edit.comments.stream -->
### Stream (Strom-Kommentar)
Umschließt die Auswahl mit einem Blockkommentar wie `/* ... */`, auch innerhalb einer Zeile.

<!-- id: edit.comments.block -->
### Block (Blockkommentar)
Umschließt die ausgewählten Zeilen mit einem Blockkommentar, die Zeichen auf eigenen Zeilen.

<!-- id: edit.comments.uncomment -->
### Uncomment (Kommentar entfernen)
Entfernt Zeilen- oder Blockkommentarzeichen aus der Auswahl (Strg+,).

## Tabs, Navigation und Eingabe

<!-- id: edit.tabsToSpaces -->
### Convert Tabs to Spaces (Tabs in Leerzeichen)
Ersetzt jeden Tab durch Leerzeichen, die Spalten bleiben (Tabweite des Fensters).

<!-- id: edit.spacesToTabs -->
### Convert Spaces to Tabs (Leerzeichen in Tabs)
Ersetzt Leerzeichen in der Einrückung durch Tabs, wo sie eine ganze Tabweite füllen.

<!-- id: edit.goto -->
### Goto (Gehe zu)
Springt zu einer Zeilennummer (Strg+G).

<!-- id: edit.jumpTo -->
### Jump To (Springe zu)
Listet die Funktionen, Klassen und anderen Tags des Dokuments; Tippen filtert, Enter springt (Alt+G). Die Tags liefert ctags (Options > Tags).

<!-- id: edit.autocomplete -->
### Autocomplete (Autovervollständigen)
Bietet Ergänzungen für das Wort links der Schreibmarke an: Schlüsselwörter des Schemas, Wörter des Dokuments und Tags (Strg+Leertaste).

<!-- id: edit.insertClip -->
### Insert Text Clip (Textbaustein einfügen)
Fügt den Textbaustein ein, dessen Kürzel links der Schreibmarke steht, oder lässt einen aus einer Liste wählen (Strg+Alt+Leertaste). Die Bausteine stehen im Fenster Text Clips (View > Windows).
