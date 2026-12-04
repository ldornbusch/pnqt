<!-- ui: dialog.open, dialog.saveAs -->
# Open and Save As

The dialogs of **File > Open** (Ctrl+O) and **File > Save As**. They are the usual file dialogs with one extra list each: the encoding when opening, the line endings when saving.

## Open

![The Open dialog](../images/dialogs/open.png)

Select one or more files and click **Open**; each one opens in its own window. **Files of type** shows *All Files* or only the files of one language, such as `C / C++ (*.c *.cpp *.h ...)`; there is one entry for every scheme, built from the file types the scheme knows.

<!-- id: open.encoding -->
### Encoding
*Automatic* finds the encoding for you: from the byte order mark if the file has one, else UTF-8 if the text is valid UTF-8, else ANSI. If a file shows strange characters, open it again with the right encoding chosen here. See [Encodings](../guides/encodings.md).

## Save As

![The Save As dialog](../images/dialogs/save-as.png)

Saves the document under a new name or in another folder; a new, unsaved document gets this dialog the first time you save it. **Files of type** is the same list as in the Open dialog and filters which files you see in the folder.

<!-- id: saveAs.format -->
### File Format
*No change to the file format* keeps the document's line endings. The other entries convert them to Windows (CR+LF), Unix (LF) or Macintosh (CR) before saving, for example when a file goes to another system.
