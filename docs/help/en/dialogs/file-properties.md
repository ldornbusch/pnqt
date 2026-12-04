<!-- ui: dialog.fileProperties -->
# File Properties

![The File Properties dialog](../images/dialogs/file-properties.png)

**File > Properties** (Alt+Enter), also on a document tab's context menu, shows facts about the current document and lets you change how it is highlighted and saved. The changes apply when you click **OK**.

## About the file

The upper part is for reading only: the file name, its folder, the size on disk and when it was last saved (not shown for a new, unsaved document), then the number of lines, characters and words of the text as it is now. You can select and copy the values.

## Settings

<!-- id: fileProperties.scheme -->
### Scheme
The language the document is highlighted as, the same as choosing it from the scheme list on the toolbar. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- id: fileProperties.lineEndings -->
### Line Endings
**Windows (CRLF)**, **Unix (LF)** or **Macintosh (CR)**. Choosing another one converts the line ends already in the document, and new lines use it too.

<!-- id: fileProperties.encoding -->
### Encoding
The character encoding the file is saved in, such as UTF-8 or ANSI. If the text has characters that ANSI cannot hold, PN-Qt asks first. See [Encodings](../guides/encodings.md).

<!-- id: fileProperties.tabWidth -->
### Tab Width
How many columns a tab takes in this document.

**Line Endings**, **Encoding** and **Tab Width** are greyed out while the document is write-protected (**File > Write Protect**).
