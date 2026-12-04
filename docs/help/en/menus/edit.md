<!-- ui: menu.edit -->
<!-- order: 2 -->
# Edit menu

![The Edit menu](../images/menus/edit.png)

Editing commands for the active document. The keys are the defaults; Tools > Options > Keyboard changes them.

<!-- id: edit.undo -->
### Undo
Takes back the last change (Ctrl+Z).

<!-- id: edit.redo -->
### Redo
Does again what Undo took back (Ctrl+Y).

<!-- id: edit.cut -->
### Cut
Moves the selection to the clipboard (Ctrl+X).

<!-- id: edit.copy -->
### Copy
Copies the selection to the clipboard (Ctrl+C).

<!-- id: edit.copyRtf -->
### Copy as RTF
Copies the selection with its colours and fonts, as RTF and HTML (Ctrl+Alt+C). Paste it into a word processor or an e-mail to keep the highlighting.

<!-- id: edit.paste -->
### Paste
Inserts the clipboard at the caret, replacing the selection (Ctrl+V).

<!-- id: edit.clipboardSwap -->
### Clipboard Swap
Exchanges the selection with the clipboard: the selection goes to the clipboard and the clipboard's text takes its place (Ctrl+Shift+C).

<!-- ui: menu.edit.line -->
## Line

Commands for the line with the caret (or every line of the selection).

<!-- id: edit.line.cut -->
### Cut Line
Moves the whole line to the clipboard (Ctrl+L).

<!-- id: edit.line.copy -->
### Copy Line
Copies the whole line to the clipboard (Ctrl+Shift+T).

<!-- id: edit.line.delete -->
### Delete Line
Deletes the whole line without touching the clipboard (Ctrl+Shift+L).

<!-- id: edit.line.duplicate -->
### Duplicate Line
Inserts a copy of the line below it (Ctrl+D).

<!-- id: edit.line.transpose -->
### Transpose Lines
Swaps the line with the one above it (Ctrl+T).

<!-- id: edit.line.moveUp -->
### Move Line Up
Moves the line (or the selected lines) up by one.

<!-- id: edit.line.moveDown -->
### Move Line Down
Moves the line (or the selected lines) down by one.

<!-- ui: menu.edit.selection -->
## Selection

Commands that change the selected lines; without a selection they work on the whole document.

<!-- id: edit.selection.compressWhitespace -->
### Compress Whitespace
Turns every run of spaces and tabs into a single space; the indentation stays.

<!-- id: edit.selection.duplicate -->
### Duplicate
Inserts a copy of the selection right after it (Alt+D).

<!-- id: edit.selection.stripTrailing -->
### Strip Trailing Blanks
Removes spaces and tabs at the ends of the lines (Alt+Shift+W).

<!-- id: edit.selection.removeBlankLines -->
### Remove Blank Lines
Deletes the empty lines, also lines with only spaces or tabs.

<!-- id: edit.selection.joinLines -->
### Join Lines
Joins the selected lines into one line.

<!-- id: edit.selection.splitLines -->
### Split Lines
Breaks long lines at word boundaries so that they fit the width of the window.

## Case and selection

<!-- id: edit.lowercase -->
### Lowercase
Makes the selection lower case (Ctrl+U).

<!-- id: edit.uppercase -->
### Uppercase
Makes the selection upper case (Ctrl+Shift+U).

<!-- id: edit.selectAll -->
### Select All
Selects the whole document (Ctrl+A).

<!-- ui: menu.edit.comments -->
## Comments

Comment marks come from the document's scheme (for C++ `//` and `/* */`). A scheme without them leaves these commands greyed out.

<!-- id: edit.comments.line -->
### Line
Puts a line comment mark in front of each selected line (Ctrl+.).

<!-- id: edit.comments.stream -->
### Stream
Wraps the selection in a block comment, such as `/* ... */`, also inside a line.

<!-- id: edit.comments.block -->
### Block
Wraps the selected lines in a block comment, the marks on lines of their own.

<!-- id: edit.comments.uncomment -->
### Uncomment
Removes line or block comment marks from the selection (Ctrl+,).

## Tabs, navigation and input

<!-- id: edit.tabsToSpaces -->
### Convert Tabs to Spaces
Replaces every tab with spaces, keeping the columns (the window's tab width).

<!-- id: edit.spacesToTabs -->
### Convert Spaces to Tabs
Replaces spaces in the indentation with tabs where they fill a whole tab width.

<!-- id: edit.goto -->
### Goto
Jumps to a line number (Ctrl+G).

<!-- id: edit.jumpTo -->
### Jump To
Lists the functions, classes and other tags of the document; type to filter, Enter jumps (Alt+G). The tags come from ctags (Options > Tags).

<!-- id: edit.autocomplete -->
### Autocomplete
Offers completions for the word left of the caret: keywords of the scheme, words of the document and tags (Ctrl+Space).

<!-- id: edit.insertClip -->
### Insert Text Clip
Inserts the text clip whose shortcut is left of the caret, or lets you pick one from a list (Ctrl+Alt+Space). Clips are kept in the Text Clips pane (View > Windows).
