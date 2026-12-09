<!-- ui: dialog.find, find.tabs -->
# Find and Replace

One dialog with four tabs: **Find** (Ctrl+F), **Replace** (Ctrl+R or Ctrl+H), **Find in Files** (Ctrl+Shift+F) and **Replace in Files**. It stays open while you work and turns see-through when it loses the focus (**Tools > Options > General > Interface**), and F3 repeats the last search after you close it.

<!-- id: find.what, find.replaceWith -->
### Find what and Replace with
**Find what** is the text or regular expression to find, and **Replace with**, on the two Replace tabs, what to put in its place. Both lists keep your recent entries, and the **▸** button next to them inserts regular expression parts or, for the replacement, tokens such as `$1` for the first group.

<!-- id: find.wholeWord, find.matchCase, find.searchUp, find.regex, find.backslashes -->
### Search options
**Match whole word only** finds the text only as a whole word, **Match case** makes upper and lower case count, and **Search up** searches towards the start of the document. **Regular expression** treats **Find what** as a Perl-compatible pattern with `\d`, `\w`, groups and look-around; the [Regular expressions](../guides/regular-expressions.md) guide explains them. **Allow backslash expressions** lets plain text contain `\n`, `\t`, `\r`, `\\` and `\xHH`.

<!-- id: find.scope.document, find.scope.allDocuments, find.scope.project, find.scope.selection -->
### Where to search
On the **Find** and **Replace** tabs, the **Search** box sets what is searched: the **Current document**, **All open documents** one after the other, or the open documents of the **Current project** (grayed out without an open project). **In selection** makes **Replace All** and **Mark All** work only inside the selection.

<!-- id: find.where, find.browse, find.fileTypes, find.subfolders, find.includeHidden, find.backups -->
### Searching in files
On the two Files tabs, **Find where** is a folder you type or pick with the **...** button, the current file's folder, the open files or the active project, and **File types** takes masks such as `*.cpp;*.h` (`*.*` for every file). **Search subdirectories** includes the folders inside it, and **Include hidden** also searches hidden files and folders such as `.git`. With **Keep backup copies**, Replace in Files saves the original of each changed file next to it as `<name>.bak`.

<!-- id: find.findNext, find.markAll, find.replace, find.replaceAll, find.status -->
### The buttons
**Find Next** (Enter) selects the next match, and **Mark All** highlights every match. **Replace** replaces the selected match and moves to the next one, and **Replace All** replaces every match at once, as a single undo step. On the Files tabs the first button is called **Find All**: it lists the matches in the [Find Results](../panes/find-results.md) pane, and for Replace in Files it shows a preview there with a tick per match, while **Replace All** changes the files straight away. The line at the bottom tells you what happened, such as "Passed the end of the document" or the number of replacements.
