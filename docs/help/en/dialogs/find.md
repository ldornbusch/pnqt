<!-- ui: dialog.find, find.tabs -->
# Find and Replace

One dialog with four tabs: **Find** (Ctrl+F), **Replace** (Ctrl+R or Ctrl+H), **Find in Files** (Ctrl+Shift+F) and **Replace in Files**. It stays open while you work and turns see-through when it loses the focus (Options > Interface > Find Dialog). F3 repeats the last search after the dialog is closed.

<!-- id: find.what -->
### Find what
The text or regular expression to find. The list keeps your recent searches; the ▸ button next to it inserts regular expression parts.

<!-- id: find.replaceWith -->
### Replace with
The replacement (Replace tabs). With regular expressions, `$1` or `\1` inserts the first group; the ▸ button lists the tokens.

<!-- id: find.where -->
### Find where
Where Find in Files searches: a folder you type or browse to, the current file's folder, the open files or the active project.

<!-- id: find.browse -->
### Browse
Picks the folder for Find where.

<!-- id: find.fileTypes -->
### File types
File name masks separated by `;`, for example `*.cpp;*.h`. `*.*` searches every file.

## Options

<!-- id: find.wholeWord -->
### Match whole word only
Finds the text only as a whole word, not inside a longer one.

<!-- id: find.matchCase -->
### Match case
Upper and lower case must match exactly.

<!-- id: find.regex -->
### Regular expression
Treats Find what as a Perl-compatible regular expression (`\d`, `\w`, groups, look-ahead and look-behind).

<!-- id: find.backslashes -->
### Allow backslash expressions
Lets plain text contain `\n`, `\t`, `\r`, `\\` and `\xHH` in both fields.

<!-- id: find.searchUp -->
### Search up
Searches towards the start of the document.

<!-- id: find.subfolders -->
### Search subdirectories
Find in Files also looks in the folders inside the folder.

<!-- id: find.includeHidden -->
### Include hidden
Also searches hidden files and folders (names starting with a dot, such as `.git`).

<!-- id: find.backups -->
### Keep backup copies
Replace in Files saves the original of every changed file next to it as `<name>.bak`.

## Search

<!-- id: find.scope.document -->
### Current document
Searches the active document.

<!-- id: find.scope.allDocuments -->
### All open documents
Searches every open document, one after the other.

<!-- id: find.scope.project -->
### Current project
Searches the open documents that belong to the active project. Greyed out without an open project.

<!-- id: find.scope.selection -->
### In selection
Replace All and Mark All work only inside the selection.

## Buttons

<!-- id: find.findNext -->
### Find Next
Selects the next match (Enter). In the Find in Files tab it starts the search; the results appear in the Find Results pane.

<!-- id: find.markAll -->
### Mark All
Highlights every match in the document, or only in the selection with In selection.

<!-- id: find.replace -->
### Replace
Replaces the selected match and selects the next one.

<!-- id: find.replaceAll -->
### Replace All
Replaces every match at once, as one undo step. In the Replace in Files tab it changes the files without a preview; Find Next there shows a preview with a tick per match first.

<!-- id: find.status -->
### Status line
Shows what happened: "Passed the end of the document", the number of replacements, or why nothing was found.
