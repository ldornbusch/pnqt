<!-- ui: diffWindow, diff.toolbar -->
# Diff Result window

The Diff Result window shows two texts side by side with their differences marked: lines only on the left in red, lines only on the right in green, and changed lines in yellow with the changed words picked out. **Tools > Compare Files** (Ctrl+Alt+D), **Compare with Saved Version** and **Compare with Clipboard** open one, and so does **Compare** in the Projects and Find Results panes. Both sides scroll and zoom together, with empty rows where one side has nothing, so matching lines stay level. More in [Compare and overlay](../guides/compare-and-overlay.md).

<!-- id: diff.leftTitle, diff.rightTitle, diff.left, diff.right -->
### The two sides
Above each side, its title gives the name of the text and where it comes from; `*` means unsaved changes, and "(read only)" marks a side you cannot edit, such as the saved version of a file. Both sides are editors, and the differences are worked out again as you type. **Save Changed Side** writes a side back to its file or document, and closing the window with unsaved changes asks whether to save them.

<!-- id: diff.toolbar, overviewBar, diff.status, diff.transparency -->
### Toolbar and overview
The toolbar moves between the changes (F7 and Shift+F7), copies the change at the caret to the other side, ignores spaces or case, swaps the sides, saves, exports a unified diff and switches to the **Overlay View**, which lays the sides on top of each other so that a difference stands out as a coloured spot; there the slider sets how see-through the top side is (Ctrl+Alt+Up and Ctrl+Alt+Down). The same commands are in **Tools > Diff** ([Tools menu](../menus/tools.md)). The strip at the right edge shows where the changes are in the whole text (click or drag to jump), and the summary counts the changes and the added and removed lines, or says the documents are identical.
