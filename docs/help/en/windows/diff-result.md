<!-- ui: diffWindow, diff.toolbar -->
# Diff Result window

Shows two texts side by side with their differences marked: lines only on the left in red, lines only on the right in green, and changed lines in yellow with the changed words picked out. Tools > Compare Files (Ctrl+Alt+D), Compare with Saved Version and Compare with Clipboard open one, and so does Compare in the Projects and Find Results panes ([Compare](../dialogs/compare.md)). Both sides scroll and zoom together, with empty rows where one side has nothing, so matching lines always stay level. More in [Compare and overlay](../guides/compare-and-overlay.md).

<!-- id: diff.toolbar -->
### Toolbar
Moves between the changes (F7 and Shift+F7), copies the change at the caret to the other side, switches whether spaces or case count, swaps the sides, saves, exports a unified diff and switches to the overlay view. The same commands are in Tools > Diff ([Tools menu](../menus/tools.md)).

<!-- id: diff.leftTitle -->
### Left title
The name of the left text and where it comes from. `*` means it has changes you have not saved; "(read only)" marks a side you cannot edit, such as the saved version of a file.

<!-- id: diff.rightTitle -->
### Right title
The same for the right text.

<!-- id: diff.left -->
### Left side
An editor for the left text. You can change it here, and the differences are worked out again as you type; Save Changed Side writes it back to its file or document.

<!-- id: diff.right -->
### Right side
The right text, editable in the same way.

<!-- id: overviewBar -->
### Overview
The strip at the right edge shows where all the changes are in the whole text. Click or drag in it to jump there.

<!-- id: diff.status -->
### Summary
The number of changes and of added and removed lines, or "The documents are identical".

## Overlay view

Tools > Diff > Overlay View lays the two sides on top of each other instead of next to each other, the top one see-through, so a difference stands out as a blurred or coloured spot. Flip Overlay puts the other side on top.

<!-- id: diff.transparency -->
### Transparency
How see-through the top side is (Ctrl+Alt+Up and Ctrl+Alt+Down). It is shown only in the overlay view.

## Closing

If you changed a side and close the window, PN-Qt asks whether to save those changes.
