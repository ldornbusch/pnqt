<!-- ui: diffWindow, diff.toolbar -->
# Diff Result window

The Diff Result window shows two texts side by side with their differences marked: lines only on the left in red, lines only on the right in green, and changed lines in yellow with the changed words picked out. **Tools > Compare Files** (Ctrl+Alt+D), **Compare with Saved Version** and **Compare with Clipboard** open one, and so does **Compare** in the Projects and Find Results panes ([Compare](../dialogs/compare.md)). Both sides scroll and zoom together, with empty rows where one side has nothing, so matching lines always stay level. More in [Compare and overlay](../guides/compare-and-overlay.md).

<!-- id: diff.toolbar -->
### Toolbar
The toolbar moves between the changes (F7 and Shift+F7), copies the change at the caret to the other side, switches whether spaces or case count, swaps the sides, saves, exports a unified diff and switches to the overlay view. The same commands are in **Tools > Diff** ([Tools menu](../menus/tools.md)).

<!-- id: diff.leftTitle, diff.rightTitle, diff.left, diff.right -->
### The two sides
Above each side, its title gives the name of the text and where it comes from; `*` means it has changes you have not saved, and "(read only)" marks a side you cannot edit, such as the saved version of a file. Both sides are editors: you can change the text right here, and the differences are worked out again as you type. **Save Changed Side** writes a side back to its file or document, and if you close the window with unsaved changes, PN-Qt asks whether to save them.

<!-- id: overviewBar, diff.status -->
### Overview and summary
The strip at the right edge shows where the changes are in the whole text; click or drag in it to jump there. The summary gives the number of changes and of added and removed lines, or says "The documents are identical".

## Overlay view

**Tools > Diff > Overlay View** lays the two sides on top of each other instead of next to each other, the top one see-through, so a difference stands out as a blurred or coloured spot. **Flip Overlay** puts the other side on top.

<!-- id: diff.transparency -->
### Transparency
Sets how see-through the top side is (Ctrl+Alt+Up and Ctrl+Alt+Down). It is shown only in the overlay view.
