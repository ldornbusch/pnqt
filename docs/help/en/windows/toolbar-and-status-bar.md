<!-- ui: toolbar.standard -->
# Toolbar and status bar

The toolbar below the menus holds the most used commands; the status bar at the bottom tells you about the active document. View > Toolbar and View > Status Bar hide or show them. Hover over a button to see what it does and its shortcut.

## Toolbar

As in PN 2.4 it starts with New, Open, Save, Save All, Close, Undo, Redo, Cut, Copy and Paste, followed by the scheme box, Find in Files and the find box. Tools > Customize Toolbar changes the buttons and their order ([Customize Toolbar](../dialogs/customize-toolbar.md)).

<!-- id: toolbar.new -->
### New
Creates a new document (Ctrl+N). The arrow next to it lets you choose its scheme right away, for example a new Python or HTML file.

<!-- id: toolbar.scheme -->
### Scheme box
Shows the scheme (the language used for syntax highlighting) of the active document; pick another to change it.

<!-- id: toolbar.find -->
### Find box
Type a word and press Enter to find its next match in the active document. The list keeps your recent searches.

<!-- id: toolbar.findGo -->
### Find
Finds the text of the find box, like Enter. The arrow next to it offers Search the Web.

<!-- id: search.web -->
### Search the Web (Google)
Opens a web search for the text in the find box, or for the word at the caret when the box is empty.

## Status bar

<!-- id: status.selection -->
### Messages
The wide field on the left shows how many characters are selected, and short messages from commands.

<!-- id: status.recording -->
### REC
Appears in red while a macro is being recorded. Tools > Stop Recording saves it.

<!-- id: status.position -->
### Position
The caret's line and column, and the number of lines in the document, as `[line:column] : lines`. Double-click it to go to another line.

<!-- id: status.modified -->
### Modified
Says "Modified" when the document has changes that are not saved yet.

<!-- id: status.scheme -->
### Scheme
The scheme of the active document. View > Change Scheme or the scheme box changes it.

<!-- id: status.encoding -->
### Encoding
How the file is stored, for example UTF-8, UTF-8 No Mark (without a byte order mark) or ANSI. File > Encoding changes it ([Encodings](../guides/encodings.md)).

<!-- id: status.lineEndings -->
### Line endings
CR+LF (Windows), LF (Unix) or CR (old Macintosh). Tools > Line Endings converts them.

<!-- id: status.overtype -->
### INS / OVR
Insert or overtype mode: in overtype mode what you type replaces the characters to the right. The Insert key switches, and so does a double-click here.

### MCP
Shown while the built-in MCP server is on, so AI assistants can work with PN-Qt. It lights up briefly whenever an assistant does something; hover over it for its address. See [AI assistant](../guides/ai-assistant.md).
