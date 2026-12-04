<!-- ui: dialog.fileChanged, dialog.saveReadOnly -->
# File changed and write-protected files

Two questions PN-Qt asks about files on disk: when another program has changed an open file, and when a file cannot be saved because it is write-protected.

## File Changed

PN-Qt notices when a file you have open was changed by another program, for example by version control or a tool. It checks when you come back to PN-Qt, switch to the window or a tool has finished.

### Yes
Reloads the file from disk. Your caret and scroll position stay, and the reload is one undo step, so Edit > Undo brings your old text back.

### No
Keeps your text as it is. The document is now marked as changed, because it no longer matches the file; saving it overwrites the other program's changes.

### Do not check for updates to this file
Stops asking about this file until you close it, useful for log files that change all the time.

## Saving a write-protected file

Appears when you save a file that is write-protected on disk, so PN-Qt cannot write to it.

### Save As
Saves your text under another name or in another folder instead; the original file stays untouched.

### Overwrite
Removes the write protection and saves over the file. If that is not allowed either, PN-Qt offers Save As.

### Cancel
Does not save; your changes stay in the editor.
