<!-- ui: menu.edit -->
<!-- order: 2 -->
# Edit menu

The Edit menu changes the text of the active document: the clipboard and undo, whole lines, the selection, letter case and comments. Its last group helps you move around and type less, with Go to Line, Jump To, autocompletion and text clips. The shortcuts shown are the defaults; **Tools > Options > General > Keyboard** changes them.

![The Edit menu](../images/menus/edit.png)

<!-- id: edit.undo, edit.redo, edit.cut, edit.copy, edit.paste, edit.copyRtf, edit.clipboardSwap -->
### Undo and the clipboard
**Undo** (Ctrl+Z) takes back the last change and **Redo** (Ctrl+Y) does it again. **Cut** (Ctrl+X) and **Copy** (Ctrl+C) put the selection on the clipboard, and **Paste** (Ctrl+V) inserts it at the caret, replacing the selection. **Copy as RTF** (Ctrl+Alt+C) copies the selection with its colours and fonts, so the highlighting survives when you paste it into a word processor or an e-mail. **Clipboard Swap** (Ctrl+Shift+C) exchanges the selection with the clipboard: the selection goes to the clipboard and the clipboard's text takes its place.

<!-- ui: menu.edit.line -->
<!-- id: edit.line.cut, edit.line.copy, edit.line.delete, edit.line.duplicate, edit.line.transpose, edit.line.moveUp, edit.line.moveDown -->
### Line
The **Line** commands work on the whole line with the caret, or on every line of the selection, so you don't have to select the line first. **Cut Line** (Ctrl+L) and **Copy Line** (Ctrl+Shift+T) put it on the clipboard, and **Delete Line** (Ctrl+Shift+L) removes it without touching the clipboard. **Duplicate Line** (Ctrl+D) inserts a copy below, **Transpose Lines** (Ctrl+T) swaps the line with the one above, and **Move Line Up** and **Move Line Down** shift it by one line.

<!-- ui: menu.edit.selection -->
<!-- id: edit.selection.compressWhitespace, edit.selection.duplicate, edit.selection.stripTrailing, edit.selection.removeBlankLines, edit.selection.joinLines, edit.selection.splitLines -->
### Selection
The **Selection** commands tidy up the selected lines, or the whole document when nothing is selected. **Compress Whitespace** turns runs of spaces and tabs into a single space (the indentation stays), **Strip Trailing Blanks** (Alt+Shift+W) removes spaces and tabs at the ends of the lines, and **Remove Blank Lines** deletes empty lines, including those with only spaces or tabs. **Join Lines** makes one line of the selected lines, and **Split Lines** breaks long lines at word boundaries to fit the window. **Duplicate** (Alt+D) inserts a copy of the selection right after it.

<!-- id: edit.lowercase, edit.uppercase, edit.selectAll -->
### Case and Select All
**Lowercase** (Ctrl+U) and **Uppercase** (Ctrl+Shift+U) change the letter case of the selection. **Select All** (Ctrl+A) selects the whole document.

<!-- ui: menu.edit.comments -->
<!-- id: edit.comments.line, edit.comments.stream, edit.comments.block, edit.comments.uncomment -->
### Comments
The comment marks come from the document's scheme, for C++ `//` and `/* */`; with a scheme that has none, these commands are greyed out. **Comments > Line** (Ctrl+.) puts a line comment in front of each selected line, **Stream** wraps the selection in a block comment such as `/* ... */`, even inside a line, and **Block** wraps whole lines with the marks on lines of their own. **Uncomment** (Ctrl+,) removes line or block comment marks from the selection.

<!-- id: edit.tabsToSpaces, edit.spacesToTabs -->
### Tabs and spaces
**Convert Tabs to Spaces** replaces every tab with spaces and keeps the columns, using the window's tab width. **Convert Spaces to Tabs** goes the other way: spaces in the indentation become tabs wherever they fill a whole tab width.

<!-- id: edit.goto, edit.jumpTo -->
### Go to Line and Jump To
**Go to Line** (Ctrl+G) jumps to a line number. **Jump To** (Alt+G) lists the functions, classes and other definitions of the document; type part of a name and press Enter to go there. The list comes from ctags (**Tools > Options > Tools > Tags**).

<!-- id: nav.back, nav.forward, nav.lastEdit -->
### Navigate Backward, Navigate Forward and Go to Last Edit
**Navigate Backward** (Alt+Left, or the mouse's back button) returns to where the caret was before the last jump, also when that was in another window; **Navigate Forward** (Alt+Right, or the mouse's forward button) goes the other way again. A jump is anything that moves the caret more than a few lines at once, such as Go to Line, a search hit, a click in Find Results, a bookmark or a window switch, and places you edited are kept too; walking through the text with the arrow keys is not. **Go to Last Edit** (Ctrl+Shift+Q) jumps to where text was last changed, and pressing it again goes to the change before that.

<!-- id: edit.autocomplete, edit.insertClip -->
### Autocomplete and text clips
**Autocomplete** (Ctrl+Space) offers completions for the word left of the caret: keywords of the language, words of the document and tags. **Insert Text Clip** (Ctrl+Alt+Space) expands the clip whose shortcut is left of the caret, or lets you pick one from a list; the clips themselves live in the [Text Clips pane](../panes/text-clips.md) and are explained in [Text clips](../guides/text-clips.md).
