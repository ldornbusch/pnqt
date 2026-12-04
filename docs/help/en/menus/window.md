<!-- ui: menu.window -->
# Window menu

![The Window menu](../images/menus/window.png)

Arranges the document windows, splits a window into several views, switches between windows and panes, and lays one window over another to compare them. The open windows are listed at the bottom of the menu; pick one to bring it to the front.

## Arranging windows

<!-- id: window.cascade -->
### Cascade
Stacks the windows diagonally so that each title bar stays visible.

<!-- id: window.tileHorizontal -->
### Tile Horizontal
Places the windows one above the other, each the full width.

<!-- id: window.tileVertical -->
### Tile Vertical
Places the windows side by side, each the full height.

<!-- id: window.arrangeIcons -->
### Arrange Icons
Lines up the minimized windows along the bottom edge.

<!-- id: window.arrangeNaturally -->
### Arrange Naturally
Sizes the windows by their content: short files get small windows, so that as many as possible are shown completely and the rest share the remaining space. Choose it again to try a different arrangement; the status bar names the one you see.

## Views

A window can show its document in several views at once, for example the top and the bottom of a long file. Editing in one view changes all of them.

<!-- id: window.splitHorizontal -->
### Split Horizontal
Splits the active view into two, one above the other.

<!-- id: window.splitVertical -->
### Split Vertical
Splits the active view into two, side by side.

<!-- id: window.closeView -->
### Close View
Closes the view with the caret; the window and the other views stay.

## Switching

<!-- id: window.next -->
### Next Window
Switches to the next document window (Ctrl+F6).

<!-- id: window.previous -->
### Previous Window
Switches to the previous document window (Ctrl+Shift+F6).

<!-- id: window.nextPane -->
### Next Pane
Moves the keyboard focus to the next part of the window: the document's views, its output and then each visible pane (F6).

<!-- id: window.previousPane -->
### Previous Pane
Moves the keyboard focus the other way round (Shift+F6).

<!-- id: window.closeAllOther -->
### Close All Other Windows
Closes every window except the active one, asking first about unsaved changes.

<!-- ui: menu.window.overlayon -->
## Overlay

A window overlay lays the active window exactly over another one, see-through, so that you see both files at once; scrolling and zoom move together. Lines only in your (the active) file are green, lines only in the other red, changed lines a mix of both. See [the overlay](../windows/overlay.md) and [Compare and overlay](../guides/compare-and-overlay.md).

The **Overlay on** submenu lists the other open windows; pick one to start the overlay with it.

<!-- id: window.overlay.swap -->
### Swap Overlay Windows
Puts the other window on top.

<!-- id: diff.next -->
### Next Difference
Jumps to the next difference (F7).

<!-- id: diff.previous -->
### Previous Difference
Jumps to the previous difference (Shift+F7).

<!-- id: window.overlay.diffColours -->
### Diff Colours
Turns the green and red colouring of the differences on or off; the lines stay aligned either way.

<!-- id: window.stopOverlay -->
### Stop Overlay
Ends the overlay and moves the windows a little apart, so that you can see both again.
