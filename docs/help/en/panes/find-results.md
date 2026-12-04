<!-- ui: dock.findResults -->
# Find Results pane

View > Windows > Find Results (Alt+F8) lists what Search > Find in Files found: one line per match with the file, the line number and the text. It opens by itself when a search starts, and the search runs in the background while you keep working. Replace in Files uses the same pane to preview its changes before anything is written ([Find and Replace](../dialogs/find.md)).

<!-- id: findResults.status -->
### Status line
Shows the search while it runs and then how many lines and files it found. If some files were skipped (binary, too large or unreadable), hover over the line to see which.

<!-- id: findResults.list -->
### Results
Double-click a result, or press Enter, to open the file with the match selected. The matched text is highlighted in each line. Ctrl+C copies the selected results.

<!-- id: findResults.stop -->
### Stop
Stops a search that is still running; what was found so far stays in the list.

<!-- id: findResults.clear -->
### Clear
Empties the list.

## Replace in Files preview

When you click Find Next in the Replace in Files tab, the pane shows every change grouped by file, with the line as it is now (Before) and as it will be (After). Nothing is changed on disk until you click Replace Selected.

<!-- id: findResults.header -->
### Tick all
The box in the column header ticks or unticks every change at once. Untick single changes, or a whole file, to leave them as they are.

<!-- id: findResults.replaceSelected -->
### Replace Selected
Writes the ticked changes into the files, keeping each file's encoding and line endings. Search > Undo Replace in Files takes the whole batch back.

## Context menu

### Open
Opens the result under the mouse, like a double-click.

### Compare
Compares the two files of the selected results (Ctrl+click results from two different files) in a [Diff Result window](../windows/diff-result.md). Not available in the replace preview.

### Copy and Copy All
Copy the selected results, or all of them, as text with file, line number and line.

### Clear
Empties the list, like the Clear button.
