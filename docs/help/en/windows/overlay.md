<!-- ui: toolbar.overlay -->
# Window overlay

**Window > Overlay on** (also in the window icon menu) lays the active window exactly over another open window, the top one see-through, so you can compare two versions of a file by eye. Both windows keep the same size, position, zoom and scrolling, and empty rows are added where one side has lines the other lacks, so matching lines stay on the same row. Lines only in your window (the one you started from) are green, lines only in the other are red, and changed lines blend to yellow or orange. More in [Compare and overlay](../guides/compare-and-overlay.md).

You can keep editing either window and the comparison follows; switching to the other window, for example with its tab, brings it to the top. Selections are hidden while the overlay is on and come back when it ends.

<!-- id: overlay.title, overlay.transparency, overlay.diffColours -->
### The overlay toolbar
While the active window is part of an overlay, a toolbar shows the names of the two windows, the top one first, in their colours. The slider sets how see-through the top window is (Ctrl+Alt+Up and Ctrl+Alt+Down), **Previous Difference** and **Next Difference** (Shift+F7 and F7) jump between the blocks of changed lines, with a count beside them, and **Diff colours** turns the colouring off while the lines stay aligned. **Swap** puts the other window on top, and **Stop Overlay** ends the overlay and moves the windows a little apart.
