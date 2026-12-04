<!-- ui: prefs.page.editor -->
# Defaults

**Tools > Options > General > Defaults**: the settings new documents and windows start with. Files you open keep their own line endings and encoding.

## Defaults

<!-- id: editor.lineNumbers, editor.wordWrap, editor.eolMarkers, editor.whitespace -->
### What new windows show
**Show Line Numbers** and **Word-Wrap** switch on line numbers and the wrapping of long lines in new windows; **View > Line Numbers** and **View > Word Wrap** change them for the active window. **Visible Line Endings** shows the line ending characters (CR, LF), and **Visible Whitespace Characters** shows spaces as dots and tabs as arrows.

<!-- id: editor.useTabs, editor.tabWidth -->
### Tabs and indentation
**Use the tab character for indentation** indents with tab characters; turn it off to indent with spaces. **Tab Width** sets how many columns a tab takes and how far one indentation step goes. A language can have its own setting under **Fonts and Colours > [Advanced](styles.advanced.md)**.

<!-- id: editor.lineEndings, editor.encoding -->
### Line endings and encoding of new files
New files get the **Line Endings** chosen here: Windows (CR+LF), Unix (LF) or Macintosh (CR), by default the ones of your system. Their **Encoding** is UTF-8 unless you choose otherwise; see [Encodings](../guides/encodings.md).

<!-- id: editor.ansiCharset -->
### Multi-Byte Character Support for ANSI files
The code page used to read and write files that are not Unicode. The default is the system code page on Windows and Windows-1252 elsewhere; choose Shift-JIS, GBK, Big5 or a Korean code page if your files are in an East Asian language.

## Minimap

<!-- id: view.minimap, view.minimapWidth -->
### Minimap
**Show the minimap in new windows** shows a small overview of the whole document at the right edge of new windows; click or drag in it to scroll. **View > Minimap** switches it for the active window, and **Width** sets how wide it is, in pixels.
