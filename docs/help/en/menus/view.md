<!-- ui: menu.view -->
# View menu

![The View menu](../images/menus/view.png)

What you see: the toolbar, status bar and panes, how the active document is shown, bookmarks, folding and night mode. Most of the display commands (line numbers, word wrap, minimap and so on) change only the active window; Tools > Options > Defaults sets them for new windows.

<!-- id: view.toolbar -->
### Toolbar
Shows or hides the toolbar. Tools > Customize Toolbar chooses its buttons.

<!-- ui: menu.view.windows -->
## Windows

The docking panes. Each one can be docked at any edge of the main window, stacked with others as tabs, or floated.

<!-- id: view.windows.project -->
### Project
Shows or hides the [Projects pane](../panes/projects.md), where you open and organise projects (Alt+F6).

<!-- id: view.windows.textClips -->
### Text Clips
Shows or hides the [Text Clips pane](../panes/text-clips.md) with your snippets (Alt+F7).

<!-- id: view.windows.findResults -->
### Find Results
Shows or hides the [Find Results pane](../panes/find-results.md), where Find in Files and Replace in Files list their matches (Alt+F8).

<!-- id: view.windows.tags -->
### Tags
Shows or hides the [Tags pane](../panes/tags.md), an outline of the functions, classes and other tags of the document (Alt+F9).

<!-- id: view.windows.scripts -->
### Scripts
Shows or hides the [Scripts pane](../panes/scripts.md) with your scripts and recorded macros (Alt+F10).

<!-- id: view.windows.fileBrowser -->
### File Browser
Shows or hides the [File Browser pane](../panes/file-browser.md) for opening files from a folder tree.

<!-- id: view.windows.openFiles -->
### Open Files
Shows or hides the [Open Files pane](../panes/open-files.md), a list of all open documents.

<!-- id: view.currentEditor -->
### Current Editor
Puts the keyboard focus back into the active document, for example after working in a pane (Shift+Esc).

## Status bar and focus mode

<!-- id: view.statusBar -->
### Status Bar
Shows or hides the status bar at the bottom of the window.

<!-- id: view.focusMode -->
### Focus Mode
Fills the screen with your documents, without window frame, menus and bars (Ctrl+Shift+F11). Press Alt or move the mouse to the top edge to reach the menu; Esc leaves focus mode and brings everything back as it was.

## Display of the document

These change the active window only.

<!-- id: view.eolMarkers -->
### Line End Markers
Shows the line ends as small CR, LF or CRLF labels.

<!-- id: view.lineNumbers -->
### Line Numbers
Shows or hides the line numbers on the left.

<!-- id: view.whitespace -->
### Mark WhiteSpace
Makes spaces and tabs visible as dots and arrows.

<!-- id: view.syntaxHighlighting -->
### Syntax Highlighting
Turns the colours of the document's scheme on or off; off shows plain text.

<!-- id: view.wordWrap -->
### Word Wrap
Wraps long lines at the window edge instead of scrolling sideways.

<!-- id: view.minimap -->
### Minimap
Shows a small overview of the whole file at the right edge of the window, with the visible part shaded. Click or drag in it to scroll.

## Bookmarks

<!-- id: view.bookmarks.toggle -->
### Toggle Bookmark
Sets or removes a bookmark on the line with the caret (Ctrl+F2). For numbered bookmarks, press Ctrl+K and a digit to set one and Ctrl+Q and the digit to jump back to it.

<!-- id: view.bookmarks.next -->
### Next Bookmark
Jumps to the next bookmark in the document (F2).

<!-- id: view.bookmarks.previous -->
### Previous Bookmark
Jumps to the previous bookmark in the document (Shift+F2).

<!-- id: view.bookmarks.clear -->
### Clear Bookmarks
Removes all bookmarks from the document.

## Zoom

<!-- id: view.zoomIn -->
### Zoom In
Makes the text of the active window bigger (Ctrl++).

<!-- id: view.zoomOut -->
### Zoom Out
Makes the text of the active window smaller (Ctrl+-).

<!-- ui: menu.view.folding -->
## Folding

Folding hides blocks of code, such as a function body, behind a single line. The fold marks in the left margin do the same with the mouse.

<!-- id: view.folding.toggle -->
### Toggle Fold
Folds or unfolds the block at the caret (Ctrl+*).

<!-- id: view.folding.collapseAll -->
### Collapse All Folds
Folds every block of the document, for a quick overview (Ctrl+Alt+-).

<!-- id: view.folding.expandAll -->
### Expand All Folds
Unfolds every block of the document again (Ctrl+Alt++).

<!-- ui: menu.schemes -->
## Change Scheme

Lists all schemes (languages). Pick one to highlight the active document as that language, for example when a file has an unusual extension. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- ui: menu.view.nightmode -->
## Night Mode

Switches between the light and the dark look, for the editor and the rest of the window. See [Schemes and themes](../guides/schemes-and-themes.md).

<!-- id: view.nightMode.system -->
### Follow System
Uses night mode whenever your desktop uses a dark style, and changes along with it.

<!-- id: view.nightMode.light -->
### Light
Always uses the light look.

<!-- id: view.nightMode.night -->
### Night
Always uses the dark look.

<!-- id: view.nightMode.toggle -->
### Toggle Night Mode
Switches between Light and Night (Ctrl+Alt+N).

## Output

<!-- id: view.individualOutput -->
### Individual Output
Shows the active window's own output area below its text, where tools that write to this window put their results (Shift+F8).

<!-- id: view.output -->
### Output
Shows or hides the [Output pane](../panes/output.md), where tools show what they print (F8). Double-click an error message there to jump to its line.
