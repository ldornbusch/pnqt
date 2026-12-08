<!-- order: 2 -->
# Encodings and line endings

A text file is just a row of bytes. The **encoding** says which bytes stand for which letters. For plain English text almost every encoding agrees, but as soon as a file contains `ä`, `€`, `ñ` or `日本`, opening it with the wrong encoding turns the letters into garbage. PN-Qt works out the encoding when it opens a file and saves the file back in the same one, so a file you only edit in one place does not change anywhere else.

## The encodings

| Name in PN-Qt | What it is | When you meet it |
|---|---|---|
| **UTF-8** | Unicode, every character of every language | The usual choice today: source code, web pages, Linux and macOS files |
| **UTF-8 with BOM** | The same, but the file starts with a short invisible marker, the *byte order mark* (BOM) | Files written by Windows tools such as Notepad |
| **UTF-16 Little Endian** / **Big Endian** | Unicode with two bytes per character, always with a marker | Some Windows files, resource and log files |
| **ANSI** | One byte per character, only a few hundred characters (Windows-1252 for Western languages) | Older files, especially from Windows |

The status bar shows the encoding of the active document.

## How PN-Qt picks the encoding

When you open a file, PN-Qt looks at it in this order:

1. A marker at the start of the file decides: UTF-8 or UTF-16.
2. Otherwise, if the bytes are valid UTF-8, the file is UTF-8. A file with only plain English letters lands here too.
3. Otherwise it is read as ANSI.

Bytes that don't fit the encoding are kept as they are, never replaced quietly: the editor shows them as bytes and saving writes them back. The one exception is a UTF-16 file with an odd number of bytes: its last byte can't be shown, so a bar says so when the file opens and PN-Qt asks before a save leaves it out.

This guesses right nearly always. If it doesn't, tell PN-Qt yourself: in **File > Open**, choose the encoding in the **Encoding** box below the file list instead of **Automatic**. See [Open and Save As](../dialogs/open-save.md).

New files get the encoding set in **Tools > Options > General > [Defaults](../options/editor.md)**, which is **UTF-8** unless you change it.

## Example: garbled text (mojibake)

A UTF-8 file contains the German word `Grüße`. If it is read as ANSI, every special letter becomes two odd characters:

```
Grüße      read as UTF-8   (correct)
GrÃ¼ÃŸe    read as ANSI    (wrong)
```

If you see `Ã` followed by another character all over a file, it is UTF-8 shown as ANSI. Choose **File > Encoding > Reinterpret As > Reinterpret as UTF-8**, or close it without saving and open it again with **Encoding** set to **UTF-8** in the **Open** dialog. The other way round (an ANSI file read as UTF-8) cannot happen with automatic detection, because such a file is not valid UTF-8.

## Converting a file

To save a file in another encoding, open it and choose the new one in **File > Encoding**, then save. The text in the editor does not change, only the bytes written to disk; until you save, the document counts as modified, so **Save All** and closing take care of it. You can also change it in **File > Properties** ([File Properties](../dialogs/file-properties.md)).

ANSI cannot hold every character. If you convert to ANSI a file that contains, say, `€` together with Greek or Chinese text, PN-Qt warns you first, because those characters would be saved as `?`. When you save an ANSI file that has picked up such characters, it offers to save it as UTF-8 instead.

## Line endings

The end of a line is also stored differently depending on where a file comes from:

| Name | Bytes | Used by |
|---|---|---|
| **Windows (CRLF)** | carriage return + line feed | Windows |
| **Unix (LF)** | line feed | Linux, macOS, most source code |
| **Macintosh (CR)** | carriage return | very old Macs only |

PN-Qt takes the line ending from the first line break in the file and keeps it; the status bar shows it. To change it, use **Tools > Line Endings**. With **Convert Automatically** ticked (the default), choosing a line ending also converts every existing line break in the file; without it, only the lines you type from now on get the new ending. **Save As** has a **File Format** box that does the same while saving, and **View > Line End Markers** shows the ends of lines as small marks.

## Good to know

If a tool, compiler or web server complains about strange characters at the start of a file, it may not like the byte order mark: switch the file from **UTF-8 with BOM** to **UTF-8**. Shell scripts with Windows line endings often fail on Linux with errors like `bad interpreter`; switch them to **Unix (LF)**.

For ANSI files in Japanese, Chinese or Korean, choose the right code page under **Multi-Byte Character Support for ANSI files** in the [Defaults](../options/editor.md) options.

Encoding and line endings of open documents are remembered with the session.
