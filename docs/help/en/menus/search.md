<!-- ui: menu.search -->
<!-- order: 3 -->
# Search menu

The Search menu finds and replaces text, in the active document or across many files at once. Most commands open the [Find and Replace](../dialogs/find.md) dialog on the right tab; the others repeat the last search without it, or search as you type.

![The Search menu](../images/menus/search.png)

<!-- id: search.find, search.findNext, search.findPrevious, search.findNextCurrentWord, search.findPreviousCurrentWord -->
### Find
**Find** (Ctrl+F) opens the **Find** tab of the dialog. Once you have searched, **Find Next** (F3) and **Find Previous** (Shift+F3) repeat the search forwards or backwards, even with the dialog closed; before the first search, **Find Next** opens the dialog. **Find Next Current Word** (Ctrl+F3) and **Find Previous Current Word** (Ctrl+Shift+F3) search for the word at the caret or the selected text, which is handy for following a variable through a file without typing its name.

<!-- id: search.replace, search.findInFiles, search.replaceInFiles, search.undoReplaceInFiles -->
### Replace, and searching in files
**Replace** (Ctrl+R or Ctrl+H) opens the **Replace** tab for the active document. **Find in Files** (Ctrl+Shift+F) searches a folder, the open files or the active project and lists the matches in the [Find Results](../panes/find-results.md) pane, where a double-click opens the file at the match. **Replace in Files** (Ctrl+Shift+R) replaces in many files at once: you can first preview every change in **Find Results** and untick the ones you want to keep. **Undo Replace in Files** puts the files back as they were before the last replacement; files that have changed since then are left alone, and **Find Results** tells you which.

<!-- id: search.quickFind -->
### Quick Find
**Quick Find** (Ctrl+/) shows a small bar at the bottom of the window that finds as you type. Enter goes to the next match, Shift+Enter to the previous one, and Esc closes the bar ([Quick Find](../windows/quick-find.md)).
