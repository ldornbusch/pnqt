<!-- ui: dock.output -->
# Output pane

View > Output (F8) shows what your tools and scripts print, for example the messages of a compiler. It opens by itself when a tool that captures its output runs. Tools can also write into the active window's own output area below the text instead (View > Individual Output, Shift+F8); both work the same way. See [Tools and scripts](../guides/tools-and-scripts.md).

<!-- id: output.view -->
### Output text
The printed text. Error and warning lines that name a file and line number are shown as links: click or double-click one to open the file at that line. Lines starting with `>` are notes from PN-Qt itself, such as the command that was run.

<!-- id: output.individual -->
### Individual output
The output area at the bottom of a document window, for tools set to show their output there. Esc in the text closes it.

## Context menu

### Copy
Copies the selected output text.

### Select All
Selects all of the output.

### Word Wrap
Wraps long lines at the edge of the pane instead of scrolling sideways. The setting is remembered.

### Clear
Empties the output.

### Hide
Closes the pane, or the individual output area.
