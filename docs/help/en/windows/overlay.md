<!-- ui: toolbar.overlay -->
# Window overlay

**Window > Overlay on** (also in the window icon menu) lays the active window exactly over another open window, the top one see-through, so you can compare two versions of a file by eye. Both windows keep the same size, position, zoom and scrolling, and empty rows are added where one side has lines the other lacks, so matching lines stay on the same row. Lines only in your window (the one you started from) are green, lines only in the other are red, and changed lines blend to yellow or orange. You can keep editing either window, and the comparison follows. More in [Compare and overlay](../guides/compare-and-overlay.md).

While the overlay is on, selections are hidden so they do not get in the way; they come back when it ends. Switching to the other window, for example with its tab, brings it to the top.

## Overlay toolbar

The overlay toolbar appears while the active window is part of an overlay and goes away when the overlay ends. **Swap** puts the other window on top (**Window > Swap Overlay Windows**), and **Stop Overlay** ends the overlay and moves the windows a little apart, so you can see both again.

<!-- id: overlay.title -->
### Window names
The names of the two windows, the top one first, in their colours: green for your window, red for the other.

<!-- id: overlay.transparency -->
### Transparency
Sets how see-through the top window is (Ctrl+Alt+Up and Ctrl+Alt+Down). The slider in the window icon menu does the same.

### Previous and Next Difference
**Previous Difference** and **Next Difference** jump to the previous or next block of changed lines (Shift+F7 and F7). The count beside them says how many there are, or "identical".

<!-- id: overlay.diffColours -->
### Diff colours
**Diff colours** switches the green and red colouring on or off; the lines stay aligned either way.
