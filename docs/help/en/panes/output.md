<!-- ui: dock.output -->
# Output pane

**View > Output** (F8) shows what your tools and scripts print, for example the messages of a compiler. It opens by itself when a tool that captures its output runs. See [Tools and scripts](../guides/tools-and-scripts.md).

<!-- id: output.view -->
### Output text
Error and warning lines that name a file and line number are shown as links: click or double-click one to open the file at that line. Lines starting with `>` are notes from PN-Qt itself, such as the command that was run. The right-click menu has **Copy** and **Select All**, **Word Wrap**, which wraps long lines at the edge of the pane instead of scrolling sideways and is remembered, **Clear** to empty the output and **Hide** to close the pane.

<!-- id: output.individual -->
### Individual output
Tools can also write into an output area at the bottom of the active document window instead (**View > Individual Output**, Shift+F8). It works just like the pane and has the same right-click menu, where **Hide** closes the area; Esc in the text closes it too.
