<!-- ui: menu.view -->
<!-- order: 4 -->
# View menu

The View menu decides what you see: which bars and panes are shown, how the active document is displayed, and whether PN-Qt looks light or dark. It also holds the bookmark and folding commands for finding your way around a long file. The display commands change only the active window; **Tools > Options > General > Defaults** sets them for new windows.

![The View menu](../images/menus/view.png)

<!-- ui: menu.view.windows -->
<!-- id: view.toolbar, view.statusBar, view.windows.project, view.windows.textClips, view.windows.findResults, view.windows.tags, view.windows.scripts, view.windows.fileBrowser, view.windows.openFiles, view.currentEditor -->
### Bars and panes
**Toolbar** and **Status Bar** show or hide the two bars; **Tools > Customize Toolbar** chooses the buttons. **Windows** lists the docking panes, each of which you can dock at any edge, stack with others as tabs, or float: [Project](../panes/projects.md) (Alt+F6), [Text Clips](../panes/text-clips.md) (Alt+F7), [Find Results](../panes/find-results.md) (Alt+F8), [Tags](../panes/tags.md) (Alt+F9), [Scripts](../panes/scripts.md) (Alt+F10), [File Browser](../panes/file-browser.md) and [Open Files](../panes/open-files.md). **Current Editor** (Shift+Esc) puts the keyboard focus back into the document after working in a pane.

<!-- id: view.output, view.individualOutput -->
### Output
**Output** (F8) shows or hides the [Output pane](../panes/output.md), where tools show what they print; double-click an error message there to jump to its line. **Individual Output** (Shift+F8) shows the active window's own output area below its text, for tools that write to that window.

<!-- id: view.focusMode -->
### Focus Mode
**Focus Mode** (Ctrl+Shift+F11) fills the screen with your documents, without window frame, menus and bars. Press Alt or move the mouse to the top edge to reach the menu; Esc brings everything back as it was.

<!-- id: view.eolMarkers, view.lineNumbers, view.whitespace, view.syntaxHighlighting, view.wordWrap, view.minimap, view.zoomIn, view.zoomOut -->
### How the document is shown
**Line Numbers** shows the numbers on the left, **Mark WhiteSpace** makes spaces and tabs visible as dots and arrows, and **Line End Markers** shows the line ends as small CR, LF or CRLF labels. **Syntax Highlighting** turns the colors of the document's scheme on or off (files over 32 MB open with it off), and **Word Wrap** wraps long lines at the window edge instead of scrolling sideways. **Minimap** adds a small overview of the whole file at the right edge, with the visible part shaded; click or drag in it to scroll (files over 32 MB and files that are not text open without it). **Zoom In** (Ctrl++) and **Zoom Out** (Ctrl+-) make the text bigger or smaller.

<!-- id: view.follow -->
### Follow File
**Follow File** (Ctrl+Shift+F12) shows the active file live as it grows, like `tail -f`: new lines appear at the bottom, light up and fade, and the window scrolls along while you are at the end. The document is read-only while you follow it; the command again loads the whole file for editing. More in [Following log files and changes](../guides/follow-mode.md).

<!-- id: view.byteView -->
### Byte View
**Byte View** shows the bytes of the file below the text, as they are stored on disk in its encoding: offset, hex bytes and characters. It follows the caret and the selection of the text and the other way round, where you can also overwrite bytes, and it colors what you can't see in the text, such as a byte order mark, non-breaking spaces, zero-width characters and invalid bytes. More in [Looking at the bytes](../guides/byte-view.md).

<!-- id: view.bookmarks.toggle, view.bookmarks.next, view.bookmarks.previous, view.bookmarks.clear -->
### Bookmarks
**Toggle Bookmark** (Ctrl+F2) sets or removes a bookmark on the line with the caret, **Next Bookmark** (F2) and **Previous Bookmark** (Shift+F2) jump between the bookmarks of the document, and **Clear Bookmarks** removes them all. For numbered bookmarks, press Ctrl+K and a digit to set one and Ctrl+Q and the digit to jump back to it.

<!-- ui: menu.view.folding -->
<!-- id: view.folding.toggle, view.folding.collapseAll, view.folding.expandAll -->
### Folding
Folding hides a block, such as a function body, behind its first line. **Toggle Fold** (Ctrl+*) folds or unfolds the block at the caret, **Collapse All Folds** (Ctrl+Alt+-) folds every block for a quick overview, and **Expand All Folds** (Ctrl+Alt++) opens them all again. The marks in the left margin do the same with the mouse.

<!-- ui: menu.schemes, menu.view.nightmode -->
<!-- id: view.nightMode.system, view.nightMode.light, view.nightMode.night, view.nightMode.toggle -->
### Scheme and night mode
**Change Scheme** lists all languages; pick one to highlight the active document as that language, for example when a file has an unusual extension. **Night Mode > Follow System** uses the dark look whenever your desktop does, **Light** and **Night** fix one look, and **Toggle Night Mode** (Ctrl+Alt+N) switches between them. Both are explained in [Schemes and themes](../guides/schemes-and-themes.md).
