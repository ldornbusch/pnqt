<!-- ui: documentTabStrip, documentTabs, editor.miniToolbar -->
# Document window

Every open file gets a window of its own inside the main window. You can maximize it, or arrange several with the commands in the [Window menu](../menus/window.md); double-clicking the empty background opens a file. Besides the text, a window has margins on the left, an optional minimap on the right and a few small bars, described below.

<!-- id: documentTabs, documentTabs.scrollLeft, documentTabs.scrollRight, documentTabs.close -->
### Tabs
Above the windows there is one tab per open window. Click a tab to switch, drag it to change the order, double-click or middle-click it to close the document, and double-click the empty part of the bar for a new one. Right-click a tab to close it or the other windows, copy the file's path, open its folder or show its properties. When there are more tabs than fit, **Scroll Left** and **Scroll Right** show the hidden ones, and **Close** (Ctrl+W) closes the active document. **Tools > Options > General** can hide the tabs, show them only while the windows are maximized, or put them at the bottom.

<!-- id: minimap -->
### Margins and minimap
On the left are the line numbers, a bookmark margin as soon as the document has bookmarks (click in it to set or remove one) and the fold margin, whose small boxes fold a function, class or element to one line and back. On the right, **View > Minimap** shows an overview of the whole file with the visible part shaded; click or drag in it to scroll. **Tools > Options > General > Defaults** sets what new windows show, including the minimap's width, and **Visual Help** turns folding off.

<!-- id: editor.miniToolbar -->
### Mini toolbar, message bar and command bar
The small buttons at the bottom of the window switch syntax highlighting, word wrap, line numbers, visible whitespace, line-end markers, the minimap and write protection for this window; **Show Mini Editor Toolbar** in **Tools > Options > General > Interface** hides them. A yellow bar above the text appears when something needs a decision, for example when the file was changed on disk, and its buttons offer what you can do. The line at the very bottom is the [command bar](command-bar.md) (Alt+X).

<!-- id: window.transparency.slider -->
### Window menu and transparency
Click the icon at the top left of a document window for its window menu, with the usual commands to move, resize and close it. Its slider makes the window see-through, to peek at what is underneath; during an overlay it sets the overlay's transparency instead. **Overlay on** lays this window over another one to compare them line by line, and **Stop Overlay** moves them apart again ([Overlay](overlay.md)).
