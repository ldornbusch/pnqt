<!-- ui: toolbar.standard -->
# Toolbar and status bar

The toolbar below the menus holds the most used commands, and the status bar at the bottom tells you about the active document. **View > Toolbar** and **View > Status Bar** hide or show them. Hover over a button to see what it does and its shortcut.

## Toolbar

As in PN 2.4 the toolbar starts with **New**, **Open**, **Save**, **Save All**, **Close**, **Undo**, **Redo**, **Cut**, **Copy** and **Paste**, followed by the scheme box, **Find in Files** and the find box. **Tools > Customize Toolbar** changes the buttons and their order ([Customize Toolbar](../dialogs/customize-toolbar.md)).

<!-- id: toolbar.new -->
### New
**New** creates a new document (Ctrl+N). The arrow next to it lets you choose its scheme right away, for example a new Python or HTML file.

<!-- id: toolbar.scheme -->
### Scheme box
Shows the scheme (the language used for syntax highlighting) of the active document; pick another to change it.

<!-- id: toolbar.find, toolbar.findGo, search.web -->
### Find box
Type a word and press Enter, or click **Find**, to find its next match in the active document; the list keeps your recent searches. The arrow next to **Find** offers **Search the Web (Google)**, which opens a web search for the text in the find box, or for the word at the caret when the box is empty.

## Status bar

<!-- id: status.selection, status.recording -->
### Messages and recording
The wide field on the left shows how many characters are selected, along with short messages from commands. **REC** appears in red next to it while a macro is being recorded, until **Tools > Stop Recording** saves it.

<!-- id: status.modified, status.scheme -->
### Modified and scheme
**Modified** shows while the document has changes that are not saved yet. The scheme field names the language the document is highlighted as; **View > Change Scheme** or the scheme box on the toolbar changes it.

<!-- id: status.position -->
### Position
The caret's line and column and the number of lines in the document, as `[line:column] : lines`. Double-click it to go to another line.

<!-- id: status.encoding, status.lineEndings -->
### Encoding and line endings
The encoding field tells you how the file is stored, for example UTF-8, UTF-8 No Mark (without a byte order mark) or ANSI; **File > Encoding** changes it ([Encodings](../guides/encodings.md)). The line endings are CR+LF (Windows), LF (Unix) or CR (old Macintosh), and **Tools > Line Endings** converts them.

<!-- id: status.overtype -->
### INS / OVR
Shows insert or overtype mode: in overtype mode, what you type replaces the characters to the right. The Insert key switches between them, and so does a double-click here.

### MCP
**MCP** is shown while the built-in MCP server is on, so AI assistants can work with PN-Qt. It lights up briefly whenever an assistant does something; hover over it for its address. See [AI assistant](../guides/ai-assistant.md).
