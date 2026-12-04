<!-- ui: menu.view -->
# View menu

![The View menu](../images/menus/view.png)

What you see: the toolbar, status bar and panes, how the active document is shown, bookmarks, folding and night mode. Most of the display commands (line numbers, word wrap, minimap and so on) change only the active window; **Tools > Options > Defaults** sets them for new windows.

<!-- id: view.toolbar -->
### Toolbar
**Toolbar** shows or hides the toolbar; **Tools > Customize Toolbar** chooses its buttons.

<!-- ui: menu.view.windows -->
## Windows

The docking panes. Each one can be docked at any edge of the main window, stacked with others as tabs, or floated.

<!-- id: view.windows.project, view.windows.textClips, view.windows.findResults, view.windows.tags, view.windows.scripts, view.windows.fileBrowser, view.windows.openFiles -->
### Showing and hiding the panes
Each command shows or hides one pane. **Project** (Alt+F6) is the [Projects pane](../panes/projects.md), where you open and organise projects, and **Text Clips** (Alt+F7) the [Text Clips pane](../panes/text-clips.md) with your snippets. **Find Results** (Alt+F8) is the [Find Results pane](../panes/find-results.md), where Find in Files and Replace in Files list their matches, and **Tags** (Alt+F9) the [Tags pane](../panes/tags.md), an outline of the functions, classes and other tags of the document. **Scripts** (Alt+F10) opens the [Scripts pane](../panes/scripts.md) with your scripts and recorded macros, **File Browser** the [File Browser pane](../panes/file-browser.md) for opening files from a folder tree, and **Open Files** the [Open Files pane](../panes/open-files.md), a list of all open documents.

<!-- id: view.currentEditor -->
### Current Editor
**Current Editor** puts the keyboard focus back into the active document, for example after working in a pane (Shift+Esc).

## Status bar and focus mode

<!-- id: view.statusBar -->
### Status Bar
**Status Bar** shows or hides the status bar at the bottom of the window.

<!-- id: view.focusMode -->
### Focus Mode
**Focus Mode** fills the screen with your documents, without window frame, menus and bars (Ctrl+Shift+F11). Press Alt or move the mouse to the top edge to reach the menu; Esc leaves focus mode and brings everything back as it was.

## Display of the document

These change the active window only.

<!-- id: view.eolMarkers, view.lineNumbers, view.whitespace, view.syntaxHighlighting, view.wordWrap -->
### Showing line ends, line numbers, whitespace and colours
**Line End Markers** shows the line ends as small CR, LF or CRLF labels, **Line Numbers** shows or hides the numbers on the left, and **Mark WhiteSpace** makes spaces and tabs visible as dots and arrows. **Syntax Highlighting** turns the colours of the document's scheme on or off; off shows plain text. **Word Wrap** wraps long lines at the window edge instead of scrolling sideways.

<!-- id: view.minimap -->
### Minimap
**Minimap** shows a small overview of the whole file at the right edge of the window, with the visible part shaded. Click or drag in it to scroll.

## Bookmarks

<!-- id: view.bookmarks.toggle, view.bookmarks.next, view.bookmarks.previous, view.bookmarks.clear -->
### Setting and jumping to bookmarks
**Toggle Bookmark** (Ctrl+F2) sets or removes a bookmark on the line with the caret. **Next Bookmark** (F2) and **Previous Bookmark** (Shift+F2) jump from one bookmark of the document to the next, and **Clear Bookmarks** removes them all. For numbered bookmarks, press Ctrl+K and a digit to set one and Ctrl+Q and the digit to jump back to it.

## Zoom

<!-- id: view.zoomIn, view.zoomOut -->
### Zoom In and Zoom Out
**Zoom In** (Ctrl++) makes the text of the active window bigger and **Zoom Out** (Ctrl+-) makes it smaller.

<!-- ui: menu.view.folding -->
## Folding

Folding hides blocks of code, such as a function body, behind a single line. The fold marks in the left margin do the same with the mouse.

<!-- id: view.folding.toggle, view.folding.collapseAll, view.folding.expandAll -->
### Folding and unfolding
**Toggle Fold** (Ctrl+*) folds or unfolds the block at the caret. **Collapse All Folds** (Ctrl+Alt+-) folds every block of the document for a quick overview, and **Expand All Folds** (Ctrl+Alt++) unfolds them all again.

<!-- ui: menu.schemes -->
## Change Scheme

Lists all schemes (languages). Pick one to highlight the active document as that language, for example when a file has an unusual extension. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- ui: menu.view.nightmode -->
## Night Mode

Switches between the light and the dark look, for the editor and the rest of the window. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- id: view.nightMode.system, view.nightMode.light, view.nightMode.night, view.nightMode.toggle -->
### Choosing light or night
**Follow System** uses night mode whenever your desktop uses a dark style and changes along with it. **Light** and **Night** always use the light or the dark look, and **Toggle Night Mode** (Ctrl+Alt+N) switches between the two.

## Output

<!-- id: view.output -->
### Output
**Output** shows or hides the [Output pane](../panes/output.md), where tools show what they print (F8). Double-click an error message there to jump to its line.

<!-- id: view.individualOutput -->
### Individual Output
**Individual Output** shows the active window's own output area below its text, where tools that write to this window put their results (Shift+F8).
