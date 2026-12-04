<!-- ui: dialog.compare -->
# Compare Files

![The Compare Files dialog](../images/dialogs/compare.png)

Tools > Compare Files (Ctrl+Alt+D) picks two files or open documents and shows their differences side by side in a [Diff Result window](../windows/diff-result.md). It starts with the current document on the right and another open one on the left. See [Compare and overlay](../guides/compare-and-overlay.md) for the other ways to compare.

<!-- id: compare.left -->
### Left (old)
The older version: pick an open document from the list, or type or paste the path of a file. Open documents are compared as they are in the editor, including unsaved changes.

### ... (left)
Chooses a file for the left side.

<!-- id: compare.right -->
### Right (new)
The newer version, chosen the same way as the left side.

### ... (right)
Chooses a file for the right side.

### Swap
Exchanges the left and right side.

### Compare
Opens the Diff Result window. Greyed out until both sides are set; the red line above the buttons says what is missing, for example a file that does not exist.
