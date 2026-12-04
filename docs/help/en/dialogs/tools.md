<!-- ui: dialog.tools, dialog.tool -->
# Tools

**Tools > Add Tools** sets up external tools: compilers, linters, formatters or any other program you want to run on your files from the Tools menu. The same list is on the **Tools** page of **Tools > Options**, and the [Tools and scripts](../guides/tools-and-scripts.md) guide has examples.

![The Tools dialog](../images/dialogs/tools.png)

<!-- id: tools.scheme, tools.list, tools.add, tools.edit, tools.remove, tools.up, tools.down -->
### The tool lists
**Scheme** chooses which list you are editing: *Global Tools* are always in the Tools menu, a scheme's tools only for documents of that scheme, and project tools only while a project is open. The list shows the tools in menu order with their command, parameters and shortcut. **Add** and **Edit** (or a double-click) open the tool editor described below, **Remove** deletes a tool, and **Move Up** and **Move Down** change its place in the menu. **OK** saves the lists and updates the Tools menu; **Cancel** forgets the changes.

## The tool editor

Adding or editing a tool opens its own dialog with two pages, **Properties** and **Console I/O**.

![The tool editor](../images/dialogs/tool.png)

<!-- id: tool.name, tool.command, tool.folder, tool.params, tool.symbols -->
### What to run
**Name** is what the tool is called in the Tools menu, and **Command** the program to run: a name on the system path such as `make` or `python3`, or a full path chosen with **...**. **Folder** is where it runs (new tools start with `%d`, the folder of the current file), and **Parameters** are its command-line arguments, such as `"%f"` for the current file in quotes. **Special Symbols** lists everything you can use there, from the word at the caret to project paths and environment variables, and inserts one on a double-click; `%?` asks for the parameters each time, and **Use forward slashes in paths** writes paths with `/` for Unix-style tools on Windows.

<!-- id: tool.shortcut, tool.save -->
### Shortcut and saving
**Shortcut** runs the tool with a key combination: press the keys in the box, **Clear** removes them, and a note warns you when another command already uses them. **Save** decides what is saved before the tool runs, which matters for compilers that read the file from disk. Tick **This tool will modify the current file.** for tools that rewrite it, such as a formatter, so that the file is reloaded afterwards.

<!-- id: tool.stdin, tool.capture, tool.outputTo -->
### Input and output
**Pass my selection to this tool using Standard Input** sends the selected text, or the whole document, to the tool. **Capture output?** shows what the tool prints, and **Clear output before running?** starts each run with an empty output. **Output** chooses where it goes: the [Output pane](../panes/output.md), the window's own output area, or *Replace my selection*, which turns the tool into a text filter whose output replaces the text in one undo step (nothing changes if the tool fails).

<!-- id: tool.customParser, tool.pattern, tool.test, tool.testResult -->
### Finding errors in the output
**Use the built-in error parser.** recognises the messages of common compilers and interpreters, so that a click on an error goes to its line. For other tools, **Look for a custom pattern** and write a **Pattern** in which `%f` stands for the file name, `%l` for the line and `%c` for the column, for example `%f:%l: `; the rest is a regular expression. Paste a line of real output into **Testing** to see what the pattern finds in it, or why it doesn't match.
