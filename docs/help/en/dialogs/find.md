<!-- ui: dialog.find, find.tabs -->
# Find and Replace

One dialog with four tabs: **Find** (Ctrl+F), **Replace** (Ctrl+R or Ctrl+H), **Find in Files** (Ctrl+Shift+F) and **Replace in Files**. It stays open while you work and turns see-through when it loses the focus (**Options > Interface > Find Dialog**). F3 repeats the last search after the dialog is closed.

<!-- id: find.what -->
### Find what
The text or regular expression to find. The list keeps your recent searches, and the **▸** button next to it inserts regular expression parts.

<!-- id: find.replaceWith -->
### Replace with
The replacement, on the two Replace tabs. With regular expressions, `$1` or `\1` inserts the first group; the **▸** button lists the tokens.

<!-- id: find.where, find.browse, find.fileTypes -->
### Find where and File types
**Find where** is where Find in Files searches: a folder you type or pick with the **...** button, the current file's folder, the open files or the active project. **File types** takes file name masks separated by `;`, for example `*.cpp;*.h`, and `*.*` searches every file.

## Options

<!-- id: find.wholeWord, find.matchCase, find.searchUp -->
### Whole word, case and direction
**Match whole word only** finds the text only as a whole word, not inside a longer one. With **Match case**, upper and lower case must match exactly. **Search up** searches towards the start of the document.

<!-- id: find.regex -->
### Regular expression
Treats **Find what** as a Perl-compatible regular expression (`\d`, `\w`, groups, look-ahead and look-behind).

<!-- id: find.backslashes -->
### Allow backslash expressions
Lets plain text contain `\n`, `\t`, `\r`, `\\` and `\xHH` in both fields.

<!-- id: find.subfolders, find.includeHidden, find.backups -->
### Options for files
**Search subdirectories** makes Find in Files also look in the folders inside the folder, and **Include hidden** also searches hidden files and folders (names starting with a dot, such as `.git`). With **Keep backup copies**, Replace in Files saves the original of every changed file next to it as `<name>.bak`.

<!-- id: find.scope.document, find.scope.allDocuments, find.scope.project, find.scope.selection -->
### Where to search
The **Search** box sets what Find and Replace work on. **Current document** searches the active document, and **All open documents** searches every open document, one after the other. **Current project** searches the open documents that belong to the active project; it is greyed out when no project is open. **In selection** makes **Replace All** and **Mark All** work only inside the selection.

## Buttons

<!-- id: find.findNext, find.markAll -->
### Find Next and Mark All
**Find Next** (Enter) selects the next match. On the two Files tabs the button is called **Find All** and starts the search; the results appear in the Find Results pane. **Mark All** highlights every match in the document, or only in the selection with **In selection**.

<!-- id: find.replace, find.replaceAll -->
### Replace and Replace All
**Replace** replaces the selected match and selects the next one. **Replace All** replaces every match at once, as one undo step. In the Replace in Files tab it changes the files without a preview, while **Find All** there first shows a preview with a tick per match.

<!-- id: find.status -->
### Status line
Shows what happened: "Passed the end of the document", the number of replacements, or why nothing was found.
