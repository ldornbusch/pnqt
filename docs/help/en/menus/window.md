<!-- ui: menu.window -->
<!-- order: 6 -->
# Window menu

The Window menu arranges the document windows inside the main window, splits a window into several views of the same document, and moves between windows and panes. It can also lay one window over another to compare them line by line. The open windows are listed at the bottom of the menu; pick one to bring it to the front.

![The Window menu](../images/menus/window.png)

<!-- id: window.cascade, window.tileHorizontal, window.tileVertical, window.arrangeIcons, window.arrangeNaturally -->
### Arranging windows
**Cascade** stacks the windows diagonally so that each title bar stays visible, **Tile Horizontal** places them one above the other and **Tile Vertical** side by side, and **Arrange Icons** lines up the minimized windows along the bottom edge. **Arrange Naturally** sizes the windows by their content instead: short files get small windows, so that as many as possible are shown completely and the rest share the remaining space. Choose it again to try another arrangement; the status bar names the one you see.

<!-- id: window.splitHorizontal, window.splitVertical, window.closeView -->
### Split views
A window can show its document in several views at once, for example the top and the bottom of a long file, and editing in one view changes all of them. **Split Horizontal** splits the active view into two, one above the other, and **Split Vertical** side by side. **Close View** closes the view with the caret; the window and its other views stay.

<!-- id: window.next, window.previous, window.nextPane, window.previousPane, window.closeAllOther -->
### Switching and closing
**Next Window** (Ctrl+F6) and **Previous Window** (Ctrl+Shift+F6) switch between the document windows. **Next Pane** (F6) and **Previous Pane** (Shift+F6) move the keyboard focus through the parts of the main window: the document's views, its output and each visible pane. **Close All Other Windows** closes every window except the active one, asking first about unsaved changes.

<!-- ui: menu.window.overlayon -->
<!-- id: diff.next, diff.previous, window.overlay.swap, window.overlay.diffColours, window.stopOverlay -->
### Overlay
**Overlay on** lays the active window exactly over another open window, see-through, so you see both files at once while scrolling and zoom move together. Lines only in your (the active) file are green, lines only in the other are red, and changed lines show a mix of both. **Next Difference** (F7) and **Previous Difference** (Shift+F7) jump between the differences, **Swap Overlay Windows** puts the other window on top, and **Diff Colours** turns the colouring off while the lines stay aligned. **Stop Overlay** ends it and moves the two windows a little apart. More in [the overlay](../windows/overlay.md) and [Compare and overlay](../guides/compare-and-overlay.md).
