<!-- ui: menu.search -->
# Search menu

![The Search menu](../images/menus/search.png)

Finding and replacing text in the active document or across many files. Most commands open the [Find and Replace](../dialogs/find.md) dialog on the right tab; the others repeat a search without it.

## Find

<!-- id: search.find -->
### Find
Opens the Find tab of the [Find and Replace](../dialogs/find.md) dialog (Ctrl+F).

<!-- id: search.findNext -->
### Find Next
Repeats the last search (F3), even with the dialog closed. If you haven't searched yet, it opens the Find dialog.

<!-- id: search.findNextCurrentWord -->
### Find Next Current Word
Jumps to the next place where the word at the caret, or the selected text, appears (Ctrl+F3). Handy for following a variable through a file without typing its name.

<!-- id: search.findPreviousCurrentWord -->
### Find Previous Current Word
Like Find Next Current Word, but searches back towards the start (Ctrl+Shift+F3).

<!-- id: search.findPrevious -->
### Find Previous
Repeats the last search in the other direction (Shift+F3).

<!-- id: search.findInFiles -->
### Find in Files
Opens the Find in Files tab to search a folder, the open files or the active project (Ctrl+Shift+F). The matches are listed in the [Find Results](../panes/find-results.md) pane; double-click one to open the file there.

## Replace

<!-- id: search.replace -->
### Replace
Opens the Replace tab to replace text in the active document (Ctrl+R or Ctrl+H).

<!-- id: search.replaceInFiles -->
### Replace in Files
Opens the Replace in Files tab to replace text in many files at once (Ctrl+Shift+R). You can preview the changes in the Find Results pane and untick the matches you want to keep. This is new in PN-Qt; the old Programmer's Notepad could only find in files.

<!-- id: search.undoReplaceInFiles -->
### Undo Replace in Files
Puts back the files changed by the last Replace in Files. Files that have changed since then are left alone, and the Find Results pane tells you which ones. Greyed out when there is nothing to undo.

<!-- id: search.quickFind -->
### Quick Find
Shows a small search bar under the editor that finds as you type (Ctrl+/). Enter goes to the next match, Shift+Enter to the previous one, and Esc closes the bar. See [Quick Find](../windows/quick-find.md).
