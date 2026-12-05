<!-- ui: prefs.page.editor -->
# Defaults

**Tools > Options > General > Defaults** sets what new documents and windows start with. Files you open keep their own line endings and encoding, and the **View** menu changes most of these for the active window only.

<!-- id: editor.lineNumbers, editor.wordWrap, editor.eolMarkers, editor.whitespace, view.minimap, view.minimapWidth, byteView.rowBytes -->
### What new windows show
**Show Line Numbers** and **Word-Wrap** switch on line numbers and the wrapping of long lines, **Visible Line Endings** shows the CR and LF characters, and **Visible Whitespace Characters** shows spaces as dots and tabs as arrows. **Show the minimap in new windows** adds the small overview of the whole document at the right edge, and **Width** sets how wide it is, in pixels. **Bytes per row** is how many bytes a row of **View > Byte View** shows.

<!-- id: editor.useTabs, editor.tabWidth -->
### Tabs and indentation
**Use the tab character for indentation** indents with tabs instead of spaces, and **Tab Width** sets how many columns a tab takes and how far one indentation step goes. A language can have its own setting under **Fonts and Colours > [Advanced](styles.advanced.md)**.

<!-- id: editor.lineEndings, editor.encoding, editor.ansiCharset -->
### New files and ANSI
New files get the **Line Endings** chosen here, by default those of your system, and the **Encoding**, UTF-8 unless you choose otherwise ([Encodings](../guides/encodings.md)). **Multi-Byte Character Support for ANSI files** sets the code page for files that are not Unicode: the system's on Windows and Windows-1252 elsewhere, or Shift-JIS, GBK, Big5 or a Korean code page for files in an East Asian language.
