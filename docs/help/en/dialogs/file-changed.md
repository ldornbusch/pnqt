<!-- ui: dialog.fileChanged, dialog.saveReadOnly -->
# File changed and write-protected files

Two questions PN-Qt asks about files on disk: when another program has changed an open file, and when a file cannot be saved because it is write-protected.

## File Changed

PN-Qt notices when a file you have open was changed by another program, for example by version control or a tool. The active window asks as soon as its file changes, the others when you switch to them. With **Tools > Options > General > Reload files changed by other programs without asking**, documents without unsaved changes reload by themselves.

The question warns that your changes would be lost only when you have unsaved ones. **Yes** reloads the file from disk, changing only the lines that differ: your caret, scroll position, folds and bookmarks stay, the changed lines light up and fade, and the status bar says how many changes came in (click it to compare the text before and after). The reload is one undo step, so **Edit > Undo** brings your old text back. **No** keeps your text as it is; the document is then marked as changed, because it no longer matches the file, and saving it overwrites the other program's changes. **Compare** first shows the file on disk and your text side by side in a Diff Result window, without changing anything; the question comes back when you return to the document's window.

Tick **Do not check for updates to this file** to stop the question for this file until you close it, which is useful for log files that change all the time.

## Saving a write-protected file

This question appears when you save a file that is write-protected on disk, so PN-Qt cannot write to it. **Save As** saves your text under another name or in another folder instead and leaves the original file untouched. **Overwrite** removes the write protection and saves over the file; if that is not allowed either, PN-Qt offers **Save As**. **Cancel** does not save, and your changes stay in the editor.
