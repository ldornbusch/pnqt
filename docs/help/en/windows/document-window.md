<!-- ui: documentTabStrip, documentTabs, editor.miniToolbar -->
# Document window

Every open file gets a window of its own inside the main window. You can maximize it, or arrange several side by side with the commands in the [Window menu](../menus/window.md). Double-click the empty background to open a file.

## Tabs

<!-- id: documentTabs -->
### Document tabs
One tab per open window, above the windows. Click a tab to switch, drag it to change the order, double-click or middle-click it to close the document, and double-click the empty part of the bar for a new one. Right-click a tab to close it or other windows, copy the file's path, open its folder or show its properties.

<!-- id: documentTabs.scrollLeft -->
### Scroll Left
Shows the tabs further left when there are more than fit.

<!-- id: documentTabs.scrollRight -->
### Scroll Right
Shows the tabs further right.

<!-- id: documentTabs.close -->
### Close
Closes the active document (Ctrl+W), asking first if it has unsaved changes.

### Where the tabs are
Options > General can hide the tabs, show them only while the windows are maximized, or put them at the bottom of the main window.

## Margins

### Line numbers
The numbers to the left of the text. View > Line Numbers switches them on or off for this window.

### Bookmarks
As soon as a document has bookmarks, a margin shows them. Click in it to set or remove a bookmark on that line; the bookmark commands are in the [View menu](../menus/view.md).

### Folding
The narrow margin with the small boxes lets you fold a block (a function, a class, an XML element) to one line and unfold it again. Languages that support it fold; Options > Visual Help switches folding off.

## Views and extras

### Split views
Window > Split Horizontal or Split Vertical shows the same document twice, for example to see the start and the end of a long file at once. Edits appear in both views; Window > Close View removes the active one.

<!-- id: minimap -->
### Minimap
A small overview of the whole file at the right edge (View > Minimap). The shaded band is the part you see in the window: click or drag in the minimap to scroll there. Options > Defaults turns it on for new windows and sets its width.

<!-- id: editor.miniToolbar -->
### Mini toolbar
The small buttons at the bottom of the window switch syntax highlighting, word wrap, line numbers, visible whitespace, line-end markers, the minimap and write protection for this window only. Options > Interface > "Show Mini Editor Toolbar" hides them.

### Message bar
A yellow bar above the text tells you when something needs a decision, for example when the file was changed on disk or no longer exists. Its buttons offer what you can do; the × hides it.

### Command bar
A line at the bottom of the window for typing commands (Alt+X). See [Command bar](command-bar.md).

## Window icon menu

Click the icon at the top left of a document window for its window menu, with the usual commands to move, resize and close it and a few more.

<!-- id: window.transparency.slider -->
### Transparency
Makes this window see-through, to peek at what is underneath. During an overlay it sets the overlay's transparency instead.

### Overlay on
Lays this window over another open window to compare them line by line ([Overlay](overlay.md)). Stop Overlay moves the two windows apart again.
