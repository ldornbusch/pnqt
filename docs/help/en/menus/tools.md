<!-- ui: menu.tools -->
# Tools menu

![The Tools menu](../images/menus/tools.png)

Line endings and indentation of the active document, your external tools and scripts, macro recording, the command bar and file comparison. The tools you add yourself appear in this menu too; see [Tools and scripts](../guides/tools-and-scripts.md).

<!-- ui: menu.tools.lineendings -->
## Line Endings

The kind of line break the active document uses. The tick shows the current one, which is also what Enter inserts.

<!-- id: tools.lineEndings.crlf, tools.lineEndings.lf, tools.lineEndings.cr, tools.lineEndings.convert -->
### Choosing the line ending
**Windows (CRLF)** uses carriage return and line feed, **Unix (LF)** a line feed only, as on Linux and macOS, and **Macintosh (CR)** the old Macintosh carriage return only. When **Convert Automatically** is ticked, picking one of them also converts the line breaks already in the document; untick it to change only what new lines get.

## Indentation and tools

<!-- id: tools.useTabs -->
### Use Tabs
When **Use Tabs** is ticked, the Tab key and automatic indentation insert tab characters in the active document; otherwise they insert spaces.

<!-- id: tools.addTools, tools.stopTools -->
### Adding and stopping tools
**Add Tools** opens the [Tools](../dialogs/tools.md) dialog, where you add, edit or remove external tools such as a compiler or a script runner. Your tools appear in this menu just above **Add Tools**: the global ones and those for the active document's scheme. **Stop Tools** (Ctrl+Shift+K) stops all tools that are still running.

## Recording and scripts

<!-- id: tools.recordScript, tools.stopRecording -->
### Recording a macro
**Record Script** starts recording what you type and the commands you use in the active document. When you are done, **Stop Recording** ends the recording and asks for a name; the macro is saved in the [Scripts pane](../panes/scripts.md), where you can run it again. Cancel to throw the recording away.

<!-- ui: menu.scripts -->
## Scripts

Lists your scripts and recorded macros; pick one to run it on the active document. The last item opens the [Scripts pane](../panes/scripts.md).

## Command bar

<!-- id: tools.commandMode -->
### Command Mode
**Command Mode** opens the [command bar](../windows/command-bar.md) below the document, where you type commands by name, a line number such as `:42`, a search such as `/text` or a replacement such as `s/old/new/g` (Alt+X).

## Comparing

See [Compare and overlay](../guides/compare-and-overlay.md) for the ways to compare files.

<!-- id: tools.compareFiles -->
### Compare Files
**Compare Files** opens the [Compare](../dialogs/compare.md) dialog to compare two files or open windows side by side (Ctrl+Alt+D).

<!-- id: tools.compareSaved, tools.compareClipboard -->
### Comparing with the saved version or the clipboard
**Compare with Saved Version** shows what you have changed since the last save, with the file on disk on the left and your document on the right. **Compare with Clipboard** puts the text on the clipboard on the left and the active document on the right.

<!-- ui: menu.tools.diff -->
## Diff

Commands for the active [Diff Result window](../windows/diff-result.md). Where a command copies a change, it works on the change with the caret.

<!-- id: diff.next, diff.previous -->
### Next and Previous Difference
**Next Difference** (F7) and **Previous Difference** (Shift+F7) jump from one difference to the next. They also work in a window overlay.

<!-- id: diff.copyToLeft, diff.copyToRight, diff.copyAllToLeft, diff.copyAllToRight -->
### Copying changes between the sides
**Copy Change to Left** (Alt+Left) replaces the change on the left with the right side's version of it, and **Copy Change to Right** (Alt+Right) does the same the other way round. **Copy All to Left** and **Copy All to Right** replace the whole of one side with the other.

<!-- id: diff.ignoreWhitespace, diff.ignoreCase, diff.swap -->
### Ignoring whitespace and case, swapping sides
**Ignore Whitespace** ignores differences in spaces and tabs, and **Ignore Case** differences between upper and lower case. **Swap Sides** exchanges the left and the right side.

<!-- id: diff.viewOverlay, diff.overlayFlip, window.overlay.lessTransparent, window.overlay.moreTransparent -->
### The overlay view
**Overlay View** lays the two sides on top of each other instead of side by side, the top one see-through; untick it to go back to side by side. **Flip Overlay** puts the other side on top. **Less Transparent** (Ctrl+Alt+Up) and **More Transparent** (Ctrl+Alt+Down) make the top side less or more see-through; they also work in a window overlay.

<!-- id: diff.save -->
### Save Changed Side
**Save Changed Side** saves your edits in the Diff Result window back to the file. If both sides could be saved, the side with the caret is saved.

<!-- id: diff.exportPatch, diff.copyPatch -->
### Exporting a unified diff
**Export Unified Diff** saves the differences as a unified diff (`.patch`), the format that `patch` and `git apply` read. **Copy as Unified Diff** copies them to the clipboard instead, for pasting into a mail or a review.

## Settings

<!-- id: tools.customizeToolbar -->
### Customize Toolbar
**Customize Toolbar** opens the [Customize Toolbar](../dialogs/customize-toolbar.md) dialog, where you choose the toolbar buttons and their order.

<!-- id: tools.options -->
### Options
**Options** opens the [Options](../dialogs/options.md) dialog with all settings. Type in its search box to find a setting by name.
