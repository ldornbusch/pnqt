<!-- ui: menu.edit -->
<!-- order: 2 -->
# Edit menu

![The Edit menu](../images/menus/edit.png)

Editing commands for the active document. The keys are the defaults; **Tools > Options > Keyboard** changes them.

<!-- id: edit.undo, edit.redo -->
### Undo and Redo
**Undo** takes back the last change (Ctrl+Z), and **Redo** does again what Undo took back (Ctrl+Y).

<!-- id: edit.cut, edit.copy, edit.paste -->
### Cut, Copy and Paste
**Cut** moves the selection to the clipboard (Ctrl+X) and **Copy** copies it there (Ctrl+C). **Paste** inserts the clipboard at the caret, replacing the selection (Ctrl+V).

<!-- id: edit.copyRtf -->
### Copy as RTF
**Copy as RTF** copies the selection with its colours and fonts, as RTF and HTML (Ctrl+Alt+C). Paste it into a word processor or an e-mail to keep the highlighting.

<!-- id: edit.clipboardSwap -->
### Clipboard Swap
**Clipboard Swap** exchanges the selection with the clipboard: the selection goes to the clipboard and the clipboard's text takes its place (Ctrl+Shift+C).

<!-- ui: menu.edit.line -->
## Line

Commands for the line with the caret (or every line of the selection).

<!-- id: edit.line.cut, edit.line.copy, edit.line.delete -->
### Cutting, copying and deleting lines
**Cut Line** moves the whole line to the clipboard (Ctrl+L) and **Copy Line** copies it there (Ctrl+Shift+T). **Delete Line** deletes the whole line without touching the clipboard (Ctrl+Shift+L).

<!-- id: edit.line.duplicate, edit.line.transpose, edit.line.moveUp, edit.line.moveDown -->
### Duplicating and moving lines
**Duplicate Line** inserts a copy of the line below it (Ctrl+D), and **Transpose Lines** swaps the line with the one above it (Ctrl+T). **Move Line Up** and **Move Line Down** move the line, or the selected lines, up or down by one.

<!-- ui: menu.edit.selection -->
## Selection

Commands that change the selected lines; without a selection they work on the whole document.

<!-- id: edit.selection.compressWhitespace, edit.selection.stripTrailing, edit.selection.removeBlankLines -->
### Cleaning up whitespace
**Compress Whitespace** turns every run of spaces and tabs into a single space and leaves the indentation alone. **Strip Trailing Blanks** removes spaces and tabs at the ends of the lines (Alt+Shift+W), and **Remove Blank Lines** deletes the empty lines, also those with only spaces or tabs.

<!-- id: edit.selection.duplicate -->
### Duplicate
**Duplicate** inserts a copy of the selection right after it (Alt+D).

<!-- id: edit.selection.joinLines, edit.selection.splitLines -->
### Joining and splitting lines
**Join Lines** joins the selected lines into one line. **Split Lines** breaks long lines at word boundaries so that they fit the width of the window.

## Case and selection

<!-- id: edit.lowercase, edit.uppercase -->
### Lowercase and Uppercase
**Lowercase** makes the selection lower case (Ctrl+U), and **Uppercase** makes it upper case (Ctrl+Shift+U).

<!-- id: edit.selectAll -->
### Select All
**Select All** selects the whole document (Ctrl+A).

<!-- ui: menu.edit.comments -->
## Comments

Comment marks come from the document's scheme (for C++ `//` and `/* */`). A scheme without them leaves these commands greyed out.

<!-- id: edit.comments.line, edit.comments.stream, edit.comments.block, edit.comments.uncomment -->
### Commenting and uncommenting
**Line** puts a line comment mark in front of each selected line (Ctrl+.). **Stream** wraps the selection in a block comment such as `/* ... */`, also inside a line, while **Block** wraps the selected lines with the marks on lines of their own. **Uncomment** removes line or block comment marks from the selection (Ctrl+,).

## Tabs, navigation and input

<!-- id: edit.tabsToSpaces, edit.spacesToTabs -->
### Converting tabs and spaces
**Convert Tabs to Spaces** replaces every tab with spaces and keeps the columns, using the window's tab width. **Convert Spaces to Tabs** goes the other way: spaces in the indentation become tabs wherever they fill a whole tab width.

<!-- id: edit.goto -->
### Goto
**Goto** jumps to a line number (Ctrl+G).

<!-- id: edit.jumpTo -->
### Jump To
**Jump To** lists the functions, classes and other tags of the document; type to filter and press Enter to jump (Alt+G). The tags come from ctags (**Options > Tags**).

<!-- id: edit.autocomplete -->
### Autocomplete
**Autocomplete** offers completions for the word left of the caret: keywords of the scheme, words of the document and tags (Ctrl+Space).

<!-- id: edit.insertClip -->
### Insert Text Clip
**Insert Text Clip** inserts the text clip whose shortcut is left of the caret, or lets you pick one from a list (Ctrl+Alt+Space). Clips are kept in the **Text Clips** pane (**View > Windows**).
