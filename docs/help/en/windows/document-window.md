<!-- ui: documentTabStrip, documentTabs, editor.miniToolbar -->
# Document window

Every open file gets a window of its own inside the main window. You can maximize it, or arrange several side by side with the commands in the [Window menu](../menus/window.md). Double-click the empty background to open a file.

## Tabs

<!-- id: documentTabs -->
### Document tabs
Above the windows there is one tab per open window. Click a tab to switch, drag it to change the order, double-click or middle-click it to close the document, and double-click the empty part of the bar for a new one. Right-click a tab to close it or other windows, copy the file's path, open its folder or show its properties. **Options > General** can hide the tabs, show them only while the windows are maximized, or put them at the bottom of the main window.

<!-- id: documentTabs.scrollLeft, documentTabs.scrollRight, documentTabs.close -->
### Scroll Left, Scroll Right and Close
When there are more tabs than fit, **Scroll Left** and **Scroll Right** show the ones further left or right. **Close** closes the active document (Ctrl+W), asking first if it has unsaved changes.

## Margins

The numbers to the left of the text are the line numbers; **View > Line Numbers** switches them on or off for this window. As soon as a document has bookmarks, a margin shows them: click in it to set or remove a bookmark on that line, and find the bookmark commands in the [View menu](../menus/view.md).

### Folding
The narrow margin with the small boxes lets you fold a block (a function, a class, an XML element) to one line and unfold it again. Languages that support it fold; **Options > Visual Help** switches folding off.

## Views and extras

### Split views
**Window > Split Horizontal** or **Split Vertical** shows the same document twice, for example to see the start and the end of a long file at once. Edits appear in both views, and **Window > Close View** removes the active one.

<!-- id: minimap -->
### Minimap
**View > Minimap** shows a small overview of the whole file at the right edge. The shaded band is the part you see in the window; click or drag in the minimap to scroll there. **Options > Defaults** turns it on for new windows and sets its width.

<!-- id: editor.miniToolbar -->
### Mini toolbar
The small buttons at the bottom of the window switch syntax highlighting, word wrap, line numbers, visible whitespace, line-end markers, the minimap and write protection for this window only. **Options > Interface > Show Mini Editor Toolbar** hides them.

### Message bar and command bar
A yellow bar above the text tells you when something needs a decision, for example when the file was changed on disk or no longer exists. Its buttons offer what you can do, and the × hides it. The line at the bottom of the window is the [command bar](command-bar.md), for typing commands (Alt+X).

## Window icon menu

Click the icon at the top left of a document window for its window menu, with the usual commands to move, resize and close it and a few more. **Overlay on** lays this window over another open window to compare them line by line, and **Stop Overlay** moves the two windows apart again ([Overlay](overlay.md)).

<!-- id: window.transparency.slider -->
### Transparency
Makes this window see-through, to peek at what is underneath. During an overlay it sets the overlay's transparency instead.
