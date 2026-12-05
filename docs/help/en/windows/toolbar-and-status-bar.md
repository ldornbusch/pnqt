<!-- ui: toolbar.standard -->
# Toolbar and status bar

The toolbar below the menus holds the most used commands, and the status bar at the bottom tells you about the active document. **View > Toolbar** and **View > Status Bar** show or hide them, and hovering over any button or field tells you what it does.

<!-- id: toolbar.new, toolbar.scheme, toolbar.find, toolbar.findGo, search.web -->
### Toolbar
The toolbar starts with **New**, **Open**, **Save**, **Save All**, **Close**, **Undo**, **Redo**, **Cut**, **Copy** and **Paste**; the arrow next to **New** creates a document that is already, say, Python or HTML. The scheme box shows and changes the language the active document is highlighted as. In the find box, type a word and press Enter or click **Find** to find its next match; the arrow next to **Find** offers **Search the Web (Google)** for the text in the box or the word at the caret. **Tools > Customize Toolbar** changes the buttons and their order ([Customize Toolbar](../dialogs/customize-toolbar.md)).

<!-- id: status.selection, status.recording, status.modified, status.scheme -->
### Messages and document state
The wide field on the left shows short messages from commands and how many characters are selected, with a red **REC** next to it while a macro is being recorded. **Modified** shows while the document has unsaved changes, and the scheme field names the language it is highlighted as.

<!-- id: status.character, status.position, status.encoding, status.lineEndings, status.overtype -->
### Position and file format
The character field shows the code point of the character at the caret, such as `U+00E9`, with ⚠ for one that deserves a look; hover for its name and bytes, double-click it for the [Byte View](../guides/byte-view.md). The position field shows the caret's line and column and the number of lines, as `[line:column] : lines`; double-click it to go to another line. Next come the encoding, such as UTF-8 or ANSI (**File > Encoding**, see [Encodings](../guides/encodings.md)), and the line endings, CR+LF, LF or CR (**Tools > Line Endings**). **INS** or **OVR** shows whether typing inserts or overwrites the characters to the right; the Insert key or a double-click switches.

### MCP
**MCP** is shown while the built-in MCP server is on, so that AI assistants can work with PN-Qt. It lights up briefly whenever an assistant does something, and hovering shows its address ([AI assistant](../guides/ai-assistant.md)).
