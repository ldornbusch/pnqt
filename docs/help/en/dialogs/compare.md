<!-- ui: dialog.compare -->
# Compare Files

![The Compare Files dialog](../images/dialogs/compare.png)

**Tools > Compare Files** (Ctrl+Alt+D) picks two files or open documents and shows their differences side by side in a [Diff Result window](../windows/diff-result.md). It starts with the current document on the right and another open one on the left. See [Compare and overlay](../guides/compare-and-overlay.md) for the other ways to compare.

<!-- id: compare.left, compare.right -->
### Choosing the two sides
**Left (old)** takes the older version and **Right (new)** the newer one. For each side, pick an open document from the list, type or paste the path of a file, or choose a file with the **...** button next to it. Open documents are compared as they are in the editor, including unsaved changes. **Swap** exchanges the two sides.

### Compare
Opens the Diff Result window. It stays greyed out until both sides are set; the red line above the buttons says what is missing, for example a file that does not exist.
