<!-- ui: dock.findResults -->
# Find Results pane

**View > Windows > Find Results** (Alt+F8) lists what **Search > Find in Files** found: one line per match with the file, the line number and the text. It opens by itself when a search starts, and the search runs in the background while you keep working. Replace in Files uses the same pane to preview its changes before anything is written ([Find and Replace](../dialogs/find.md)).

<!-- id: findResults.list, findResults.status, findResults.stop, findResults.clear -->
### Working with the results
Double-click a result, or press Enter, to open the file with the match selected; the matched text is highlighted in each line. The right-click menu has **Open**, **Copy** and **Copy All**, which copy the selected or all results as text (Ctrl+C copies too), and **Compare**, which shows the files of two selected results side by side in a [Diff Result window](../windows/diff-result.md). The line at the top shows the search while it runs and then how many lines and files it found; if files were skipped as binary, too large or unreadable, hover over it to see which. **Stop** ends a running search and keeps what was found so far, and **Clear** empties the list.

<!-- id: findResults.header, findResults.replaceSelected -->
### Previewing Replace in Files
When you click **Find All** on the **Replace in Files** tab, the pane shows every change grouped by file, with the line as it is now (**Before**) and as it will be (**After**); nothing is written yet. Untick single changes or whole files to leave them as they are, or use the box in the column header to tick or untick everything. **Replace Selected** then writes the ticked changes, keeping each file's encoding and line endings, and **Search > Undo Replace in Files** takes the whole batch back.
