<!-- order: 12 -->
<!-- ui: byteView, byteView.menu -->
# Looking at the bytes

Many problems with text files can't be seen in the text: a byte order mark at the start, Windows line endings in a Linux script, a non-breaking space that breaks a command, a zero-width space in an identifier, or bytes that are not valid UTF-8. **View > Byte View** shows what is underneath the text you are editing, so you can find such things and fix them.

## The byte view

The byte view opens below the text of the active window. Each row shows the offset in the file (in hex), the bytes in hex and the characters they stand for. You see the bytes as they are stored in the file, in its [encoding](encodings.md): a UTF-16 file shows two bytes for each letter, and a file with a byte order mark starts with it. Right-click it to change how many bytes a row shows (8, 16 or 32), to copy bytes as hex or to close it; **Tools > Options > General > Defaults** sets the row width.

The byte view and the text are linked: put the caret before `é` in the text and the byte view's caret is on `C3`; select text and its bytes are selected. Click a byte or select bytes with the mouse or the keyboard, and the characters they belong to are selected in the text. Ctrl+C in the byte view copies the selected bytes as hex, for example `C3 A9`; Esc goes back to the text.

## Overwriting bytes

You can change bytes right in the byte view: it always overwrites (the status bar shows **OVR** while it has the focus) and never inserts or deletes, so the file keeps its length. Type two hex digits to replace the byte at the caret, or press Tab to switch to the character column and type characters there; each takes as many bytes as it needs in the file's encoding. Every change is a normal edit of the document: the text shows it at once, and Ctrl+Z undoes it.

Nothing is fixed behind your back. If an overwrite cuts a character of several bytes in two, the bytes left over are invalid and show in red, and the line below the bytes says so. The byte order mark can't be overwritten (change it with **File > Encoding**). In a UTF-16 file a code unit that is not valid UTF-16 is kept and shows in red, too. To remove or insert bytes, edit the text.

## Files that are not text

A file with NUL bytes or many control bytes, such as an image or a program, is not text. PN-Qt opens it anyway, with its bytes exactly as they are: the byte view is open, the document is write-protected, and a bar above the text says so. **Allow Overwriting** in the bar turns the protection off so you can overwrite bytes; saving then changes only those bytes. A UTF-16 file without a byte order mark looks like this too: allow overwriting and choose **File > Encoding > Reinterpret As > Reinterpret as UTF-16 Little Endian**.

## Fixing what you found

Most fixes change the length of the text, so they are made in the text, not in the byte view: **Tools > [Fix Characters](../menus/tools.md)** replaces unusual spaces, removes invisible characters, turns look-alikes into ASCII, repairs invalid bytes and normalizes line endings, in the selection or the whole document. **File > Encoding** adds or removes the byte order mark (**UTF-8** or **UTF-8 with BOM**) and converts the file to another encoding when you save; **File > Encoding > [Reinterpret As](../menus/file.md)** reads the same bytes again as another encoding, which repairs text like `Ã©` that was read with the wrong one.

## With an AI assistant

An [AI assistant](ai-assistant.md) connected over MCP can read the bytes and the character info too, list every suspicious character of a document, point you at bytes in the byte view and, with **Full control**, run the fixes. Ask it, for example, why a file looks wrong in another program.

## What the colours mean

Characters made of several bytes have a frame around their bytes. Coloured bytes deserve a closer look; hover over one to see what it is:

| Colour | What it is |
|---|---|
| Purple | The byte order mark at the start of the file |
| Blue | Line ends (CR, LF) and tabs |
| Yellow | Non-breaking spaces: they look like spaces, but programs don't treat them as spaces |
| Orange | Zero-width and other invisible characters, control characters |
| Red | Invalid bytes: not part of any UTF-8 character |
| Green | Other characters of several bytes (letters such as `é`, `€`, emoji) |

The colours come from the theme and fit night mode too.

## What a character is

The line below the bytes describes the character at the byte view's caret: its offset, its code point and Unicode name, its bytes, and a warning when it deserves a look, for example `U+00A0 NO-BREAK SPACE · C2 A0 ⚠ Non-breaking space`. The status bar shows the code point of the character at the text caret; hover over it for the same description, or double-click it to open the byte view.

To spot such characters without the byte view, set **Tools > Options > General > Visual Help > [Mark characters](../options/editor.visualHelp.md)** to **Suspicious ones**: non-breaking spaces, curly quotes in code, a Cyrillic `а` in a Latin word and invalid bytes get a coloured box, and invisible characters show as small labels such as **ZWSP**.
