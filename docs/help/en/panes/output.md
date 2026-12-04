<!-- ui: dock.output -->
# Output pane

**View > Output** (F8) shows what your tools and scripts print, for example the messages of a compiler. It opens by itself when a tool that captures its output runs ([Tools and scripts](../guides/tools-and-scripts.md)).

<!-- id: output.view, output.individual -->
### Reading the output
Error and warning lines that name a file and line are links: click one to open the file at that line. Lines starting with `>` are notes from PN-Qt itself, such as the command that was run. The right-click menu has **Copy**, **Select All**, **Word Wrap** for long lines, **Clear** and **Hide**. Tools can also write into an output area at the bottom of the document window instead (**View > Individual Output**, Shift+F8), which works the same way and closes with **Hide** or Esc.
