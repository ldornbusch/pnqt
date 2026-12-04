<!-- ui: dock.findResults -->
# Find Results pane

**View > Windows > Find Results** (Alt+F8) lists what **Search > Find in Files** found: one line per match with the file, the line number and the text. It opens by itself when a search starts, and the search runs in the background while you keep working. Replace in Files uses the same pane to preview its changes before anything is written ([Find and Replace](../dialogs/find.md)).

<!-- id: findResults.status -->
### Status line
Shows the search while it runs, and afterwards how many lines and files it found. If some files were skipped (binary, too large or unreadable), hover over the line to see which.

<!-- id: findResults.list -->
### Results
Double-click a result, or press Enter, to open the file with the match selected; the matched text is highlighted in each line. Ctrl+C copies the selected results. The right-click menu has **Open**, which works like a double-click, and **Copy** and **Copy All**, which copy the selected results or all of them as text with file, line number and line. **Compare** shows the two files of the selected results (Ctrl+click results from two different files) in a [Diff Result window](../windows/diff-result.md); it is not available in the replace preview.

<!-- id: findResults.stop, findResults.clear -->
### Stop and Clear
**Stop** ends a search that is still running and keeps what was found so far in the list. **Clear** empties the list, and so does **Clear** in the right-click menu.

## Replace in Files preview

When you click **Find Next** on the **Replace in Files** tab, the pane shows every change grouped by file, with the line as it is now (**Before**) and as it will be (**After**). Nothing is changed on disk until you click **Replace Selected**.

<!-- id: findResults.header -->
### Choosing the changes
The box in the column header ticks or unticks every change at once. Untick single changes, or a whole file, to leave them as they are.

<!-- id: findResults.replaceSelected -->
### Replace Selected
**Replace Selected** writes the ticked changes into the files, keeping each file's encoding and line endings. **Search > Undo Replace in Files** takes the whole batch back.
