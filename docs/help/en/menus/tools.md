<!-- ui: menu.tools -->
<!-- order: 5 -->
# Tools menu

The Tools menu connects the editor to the outside world: your own tools such as a compiler or a formatter, scripts and recorded macros, and file comparison. It also sets the line endings and indentation of the active document and opens the settings. The tools you add yourself appear in this menu too; see [Tools and scripts](../guides/tools-and-scripts.md).

![The Tools menu](../images/menus/tools.png)

<!-- ui: menu.tools.lineendings -->
<!-- id: tools.lineEndings.crlf, tools.lineEndings.lf, tools.lineEndings.cr, tools.lineEndings.convert, tools.useTabs -->
### Line endings and tabs
The tick under **Line Endings** shows the kind of line break the active document uses, which is also what Enter inserts: **Windows (CRLF)**, **Unix (LF)** as on Linux and macOS, or **Macintosh (CR)** from old Macs. With **Convert Automatically** ticked, picking another one also converts the line breaks already in the document; without it, only new lines get the new ending. **Use Tabs** decides whether the Tab key and automatic indentation insert tab characters or spaces.

<!-- id: tools.fix.spaces, tools.fix.invisible, tools.fix.lookAlikes, tools.fix.invalidReplace, tools.fix.invalidRemove, tools.fix.invalidAnsi, tools.fix.lineEndings -->
### Fix Characters
**Fix Characters** repairs what you can't see in the text, in the selection or, without one, the whole document, as one step that Ctrl+Z undoes: **Replace Unusual Spaces** makes non-breaking spaces plain ones, **Remove Invisible Characters** removes zero-width characters, soft hyphens and direction controls, and **Replace Look-Alikes with ASCII** turns curly quotes, dashes and Cyrillic letters inside Latin words into plain ASCII. The next three handle bytes that are not valid UTF-8: replace them with `�`, remove them, or read them as ANSI, the usual case when a Latin-1 `é` ended up in a UTF-8 file. **Normalize Line Endings** gives every line the document's line ending. See [Looking at the bytes](../guides/byte-view.md).

<!-- ui: menu.scripts -->
<!-- id: tools.addTools, tools.stopTools, tools.recordScript, tools.stopRecording -->
### Tools, scripts and macros
**Add Tools** opens the [Tools](../dialogs/tools.md) dialog, where you set up external tools; they appear in this menu above it, the global ones and those for the active document's scheme, and **Stop Tools** (Ctrl+Shift+K) stops any that are still running. **Record Script** records what you type and the commands you use, and **Stop Recording** ends the recording and asks for a name (Cancel throws it away). Recorded macros and your scripts are listed under **Scripts**, ready to run on the active document, and in the [Scripts pane](../panes/scripts.md).

<!-- id: tools.commandMode -->
### Command Mode
**Command Mode** (Alt+X) opens the [command bar](../windows/command-bar.md) below the document, where you type a command by name, a line number such as `:42`, a search such as `/text` or a replacement such as `s/old/new/g`.

<!-- id: tools.compareFiles, tools.compareSaved, tools.compareClipboard -->
### Comparing
**Compare Files** (Ctrl+Alt+D) opens the [Compare](../dialogs/compare.md) dialog to compare two files or open windows side by side. **Compare with Saved Version** shows what you have changed since the last save, with the file on disk on the left, and **Compare with Clipboard** compares the active document with the text on the clipboard. The [Compare and overlay](../guides/compare-and-overlay.md) guide walks through all of this.

<!-- ui: menu.tools.diff -->
<!-- id: diff.next, diff.previous, diff.copyToLeft, diff.copyToRight, diff.copyAllToLeft, diff.copyAllToRight -->
### Moving through and copying changes
The **Diff** commands work in the active [Diff Result window](../windows/diff-result.md). **Next Difference** (F7) and **Previous Difference** (Shift+F7) jump from one change to the next, also in a window overlay. **Copy Change to Left** (Alt+Left) replaces the change at the caret on the left with the right side's version, and **Copy Change to Right** (Alt+Right) does it the other way round; **Copy All to Left** and **Copy All to Right** replace the whole of one side with the other.

<!-- id: diff.ignoreWhitespace, diff.ignoreCase, diff.swap, diff.viewOverlay, diff.overlayFlip, window.overlay.lessTransparent, window.overlay.moreTransparent -->
### Comparing differently
**Ignore Whitespace** and **Ignore Case** hide differences in spaces and tabs or in upper and lower case, and **Swap Sides** exchanges left and right. **Overlay View** lays the two sides on top of each other instead of side by side, with the top one see-through; **Flip Overlay** puts the other side on top, and **Less Transparent** (Ctrl+Alt+Up) and **More Transparent** (Ctrl+Alt+Down) change how much shines through, also in a window overlay.

<!-- id: diff.save, diff.exportPatch, diff.copyPatch -->
### Saving and exporting
**Save Changed Side** writes your edits in the Diff Result window back to the file; if both sides could be saved, the side with the caret is saved. **Export Unified Diff** saves the differences as a `.patch` file that `patch` and `git apply` read, and **Copy as Unified Diff** puts them on the clipboard for a mail or a review.

<!-- id: tools.customizeToolbar, tools.options -->
### Customize Toolbar and Options
**Customize Toolbar** chooses the toolbar buttons and their order ([Customize Toolbar](../dialogs/customize-toolbar.md)). **Options** opens the [Options](../dialogs/options.md) dialog with all settings; type in its search box to find one by name.
