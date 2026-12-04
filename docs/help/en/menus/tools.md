<!-- ui: menu.tools -->
# Tools menu

![The Tools menu](../images/menus/tools.png)

Line endings and indentation of the active document, your external tools and scripts, macro recording, the command bar and file comparison. The tools you add yourself appear in this menu too; see [Tools and scripts](../guides/tools-and-scripts.md).

<!-- ui: menu.tools.lineendings -->
## Line Endings

The kind of line break the active document uses. The tick shows the current one, which is also what Enter inserts.

<!-- id: tools.lineEndings.crlf -->
### Windows (CRLF)
Uses Windows line endings (carriage return and line feed).

<!-- id: tools.lineEndings.lf -->
### Unix (LF)
Uses Unix line endings (line feed only), as on Linux and macOS.

<!-- id: tools.lineEndings.cr -->
### Macintosh (CR)
Uses the old Macintosh line endings (carriage return only).

<!-- id: tools.lineEndings.convert -->
### Convert Automatically
When ticked, picking a line ending above also converts the line breaks already in the document. Untick it to change only what new lines get.

## Indentation and tools

<!-- id: tools.useTabs -->
### Use Tabs
When ticked, the Tab key and automatic indentation insert tab characters in the active document; otherwise they insert spaces.

<!-- id: tools.addTools -->
### Add Tools
Opens the [Tools](../dialogs/tools.md) dialog, where you add, edit or remove external tools such as a compiler or a script runner. Your tools appear in this menu just above Add Tools: the global ones and those for the active document's scheme.

<!-- id: tools.stopTools -->
### Stop Tools
Stops all tools that are still running (Ctrl+Shift+K).

## Recording and scripts

<!-- id: tools.recordScript -->
### Record Script
Starts recording what you type and the commands you use in the active document. Use Stop Recording when you are done.

<!-- id: tools.stopRecording -->
### Stop Recording
Ends the recording and asks for a name. The macro is saved in the [Scripts pane](../panes/scripts.md), where you can run it again; cancel to throw the recording away.

<!-- ui: menu.scripts -->
## Scripts

Lists your scripts and recorded macros; pick one to run it on the active document. The last item opens the [Scripts pane](../panes/scripts.md).

## Command bar

<!-- id: tools.commandMode -->
### Command Mode
Opens the [command bar](../windows/command-bar.md) below the document, where you type commands by name, a line number such as `:42`, a search such as `/text` or a replacement such as `s/old/new/g` (Alt+X).

## Comparing

See [Compare and overlay](../guides/compare-and-overlay.md) for the ways to compare files.

<!-- id: tools.compareFiles -->
### Compare Files
Opens the [Compare](../dialogs/compare.md) dialog to compare two files or open windows side by side (Ctrl+Alt+D).

<!-- id: tools.compareSaved -->
### Compare with Saved Version
Shows what you have changed since the last save: the file on disk on the left, your document on the right.

<!-- id: tools.compareClipboard -->
### Compare with Clipboard
Compares the text on the clipboard (left) with the active document (right).

<!-- ui: menu.tools.diff -->
## Diff

Commands for the active [Diff Result window](../windows/diff-result.md). Where a command copies a change, it works on the change with the caret.

<!-- id: diff.next -->
### Next Difference
Jumps to the next difference (F7). It also works in a window overlay.

<!-- id: diff.previous -->
### Previous Difference
Jumps to the previous difference (Shift+F7).

<!-- id: diff.copyToLeft -->
### Copy Change to Left
Replaces the change on the left with the right side's version of it (Alt+Left).

<!-- id: diff.copyToRight -->
### Copy Change to Right
Replaces the change on the right with the left side's version of it (Alt+Right).

<!-- id: diff.copyAllToLeft -->
### Copy All to Left
Replaces the whole left side with the right side.

<!-- id: diff.copyAllToRight -->
### Copy All to Right
Replaces the whole right side with the left side.

<!-- id: diff.ignoreWhitespace -->
### Ignore Whitespace
Ignores differences in spaces and tabs.

<!-- id: diff.ignoreCase -->
### Ignore Case
Ignores differences between upper and lower case.

<!-- id: diff.swap -->
### Swap Sides
Exchanges the left and the right side.

<!-- id: diff.viewOverlay -->
### Overlay View
Lays the two sides on top of each other instead of side by side, the top one see-through. Untick it to go back to side by side.

<!-- id: diff.overlayFlip -->
### Flip Overlay
Puts the other side on top in the overlay view.

<!-- id: window.overlay.lessTransparent -->
### Less Transparent
Makes the top side of an overlay less see-through (Ctrl+Alt+Up). It also works in a window overlay.

<!-- id: window.overlay.moreTransparent -->
### More Transparent
Makes the top side of an overlay more see-through (Ctrl+Alt+Down).

<!-- id: diff.save -->
### Save Changed Side
Saves your edits in the Diff Result window back to the file. If both sides could be saved, the side with the caret is saved.

<!-- id: diff.exportPatch -->
### Export Unified Diff
Saves the differences as a unified diff (`.patch`), the format that `patch` and `git apply` read.

<!-- id: diff.copyPatch -->
### Copy as Unified Diff
Copies the differences to the clipboard as a unified diff, for pasting into a mail or a review.

## Settings

<!-- id: tools.customizeToolbar -->
### Customize Toolbar
Opens the [Customize Toolbar](../dialogs/customize-toolbar.md) dialog, where you choose the toolbar buttons and their order.

<!-- id: tools.options -->
### Options
Opens the [Options](../dialogs/options.md) dialog with all settings. Type in its search box to find a setting by name.
