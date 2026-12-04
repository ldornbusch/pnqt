<!-- ui: menu.window -->
# Window menu

![The Window menu](../images/menus/window.png)

Arranges the document windows, splits a window into several views, switches between windows and panes, and lays one window over another to compare them. The open windows are listed at the bottom of the menu; pick one to bring it to the front.

## Arranging windows

<!-- id: window.cascade, window.tileHorizontal, window.tileVertical, window.arrangeIcons -->
### Cascade, tile and arrange icons
**Cascade** stacks the windows diagonally so that each title bar stays visible. **Tile Horizontal** places them one above the other, each the full width, and **Tile Vertical** side by side, each the full height. **Arrange Icons** lines up the minimized windows along the bottom edge.

<!-- id: window.arrangeNaturally -->
### Arrange Naturally
**Arrange Naturally** sizes the windows by their content: short files get small windows, so that as many as possible are shown completely and the rest share the remaining space. Choose it again to try a different arrangement; the status bar names the one you see.

## Views

A window can show its document in several views at once, for example the top and the bottom of a long file. Editing in one view changes all of them.

<!-- id: window.splitHorizontal, window.splitVertical, window.closeView -->
### Splitting a window into views
**Split Horizontal** splits the active view into two, one above the other, and **Split Vertical** splits it into two side by side. **Close View** closes the view with the caret; the window and the other views stay.

## Switching

<!-- id: window.next, window.previous, window.nextPane, window.previousPane -->
### Moving between windows and panes
**Next Window** (Ctrl+F6) and **Previous Window** (Ctrl+Shift+F6) switch between the document windows. **Next Pane** (F6) moves the keyboard focus to the next part of the window: the document's views, its output and then each visible pane; **Previous Pane** (Shift+F6) goes the other way round.

<!-- id: window.closeAllOther -->
### Close All Other Windows
**Close All Other Windows** closes every window except the active one, asking first about unsaved changes.

<!-- ui: menu.window.overlayon -->
## Overlay

A window overlay lays the active window exactly over another one, see-through, so that you see both files at once; scrolling and zoom move together. Lines only in your (the active) file are green, lines only in the other red, changed lines a mix of both. See [the overlay](../windows/overlay.md) and [Compare and overlay](../guides/compare-and-overlay.md).

The **Overlay on** submenu lists the other open windows; pick one to start the overlay with it.

<!-- id: diff.next, diff.previous, window.overlay.swap, window.overlay.diffColours -->
### Working in the overlay
**Next Difference** (F7) and **Previous Difference** (Shift+F7) jump from one difference to the next. **Swap Overlay Windows** puts the other window on top. **Diff Colours** turns the green and red colouring of the differences on or off; the lines stay aligned either way.

<!-- id: window.stopOverlay -->
### Stop Overlay
**Stop Overlay** ends the overlay and moves the windows a little apart, so that you can see both again.
