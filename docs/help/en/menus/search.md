<!-- ui: menu.search -->
# Search menu

![The Search menu](../images/menus/search.png)

Finding and replacing text in the active document or across many files. Most commands open the [Find and Replace](../dialogs/find.md) dialog on the right tab; the others repeat a search without it.

## Find

<!-- id: search.find -->
### Find
**Find** opens the **Find** tab of the [Find and Replace](../dialogs/find.md) dialog (Ctrl+F).

<!-- id: search.findNext, search.findPrevious -->
### Find Next and Find Previous
**Find Next** repeats the last search (F3), even with the dialog closed, and **Find Previous** repeats it in the other direction (Shift+F3). If you haven't searched yet, **Find Next** opens the Find dialog.

<!-- id: search.findNextCurrentWord, search.findPreviousCurrentWord -->
### Searching for the word at the caret
**Find Next Current Word** jumps to the next place where the word at the caret, or the selected text, appears (Ctrl+F3), and **Find Previous Current Word** searches back towards the start (Ctrl+Shift+F3). They are handy for following a variable through a file without typing its name.

<!-- id: search.findInFiles -->
### Find in Files
**Find in Files** opens the **Find in Files** tab to search a folder, the open files or the active project (Ctrl+Shift+F). The matches are listed in the [Find Results](../panes/find-results.md) pane; double-click one to open the file there.

## Replace

<!-- id: search.replace -->
### Replace
**Replace** opens the **Replace** tab to replace text in the active document (Ctrl+R or Ctrl+H).

<!-- id: search.replaceInFiles -->
### Replace in Files
**Replace in Files** opens the **Replace in Files** tab to replace text in many files at once (Ctrl+Shift+R). You can preview the changes in the **Find Results** pane and untick the matches you want to keep. This is new in PN-Qt; the old Programmer's Notepad could only find in files.

<!-- id: search.undoReplaceInFiles -->
### Undo Replace in Files
**Undo Replace in Files** puts back the files changed by the last Replace in Files. Files that have changed since then are left alone, and the **Find Results** pane tells you which ones. It is greyed out when there is nothing to undo.

<!-- id: search.quickFind -->
### Quick Find
**Quick Find** shows a small search bar under the editor that finds as you type (Ctrl+/). Enter goes to the next match, Shift+Enter to the previous one, and Esc closes the bar. See [Quick Find](../windows/quick-find.md).
