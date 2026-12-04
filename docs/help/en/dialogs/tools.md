<!-- ui: dialog.tools, dialog.tool -->
# Tools

![The Tools dialog](../images/dialogs/tools.png)

Tools > Add Tools sets up external tools: compilers, linters, scripts or any other program you want to run on your files from the Tools menu. The same list is on the Tools page of Tools > Options. See [Tools and scripts](../guides/tools-and-scripts.md) for examples.

## The tool list

<!-- id: tools.scheme -->
### Scheme
Which list of tools you are editing. *Global Tools* are always in the Tools menu, a scheme's tools only for documents of that scheme, and project tools only while a project is open (for all projects or for one project template).

<!-- id: tools.list -->
### Tool list
The tools of the chosen list, in the order of the Tools menu, with their command, parameters and shortcut. Double-click a tool to edit it.

<!-- id: tools.add -->
### Add
Creates a new tool in this list with the tool editor below.

<!-- id: tools.edit -->
### Edit
Opens the selected tool in the tool editor.

<!-- id: tools.remove -->
### Remove
Deletes the selected tool.

<!-- id: tools.up -->
### Move Up
Moves the selected tool up, and so up in the Tools menu.

<!-- id: tools.down -->
### Move Down
Moves the selected tool down.

### OK
Saves the lists and updates the Tools menu. **Cancel** forgets all changes made in the dialog.

## New Tool and Edit Tool: Properties

![The tool editor](../images/dialogs/tool.png)

<!-- id: tool.name -->
### Name
The name of the tool in the Tools menu.

<!-- id: tool.command -->
### Command
The program to run: a name found on the system path, such as `make` or `python3`, or a full path. **...** chooses the program file.

<!-- id: tool.folder -->
### Folder
The working folder the tool runs in. New tools start with `%d`, the folder of the current file.

<!-- id: tool.params -->
### Parameters
The command-line arguments, with special symbols that are filled in when the tool runs, such as `%f` for the file name. Put quotes around arguments that may contain spaces, for example `"%f"`.

<!-- id: tool.shortcut -->
### Shortcut
A key combination that runs the tool; press the keys in the box, **Clear** removes them. A note warns you when another command already uses the keys, since then neither would work.

### This tool will modify the current file.
Reloads the file when the tool has finished, for tools that rewrite the file, like a code formatter. A file with unsaved changes is not reloaded.

<!-- id: tool.save -->
### Save
What to save before the tool runs: nothing, the current file, all open files, or the files of the project group. Choose this for compilers, which read the file from disk.

### Use forward slashes in paths
Writes paths in the symbols with `/` instead of `\`, for Unix-style tools on Windows.

<!-- id: tool.symbols -->
### Special Symbols
Everything you can use in Parameters and Folder: the file name and folder, line, column and word at the caret, project and project group paths, project template settings and environment variables. `%?` asks for the parameters each time the tool runs. Double-click a symbol to insert it.

## New Tool and Edit Tool: Console I/O

<!-- id: tool.stdin -->
### Pass my selection to this tool using Standard Input
Sends the selected text to the tool as its input, or the whole document when nothing is selected.

<!-- id: tool.capture -->
### Capture output?
Shows what the tool prints instead of just running it. The options below only work with this on.

<!-- id: tool.outputTo -->
### Output
Where the output goes: the [Output pane](../panes/output.md), the document window's own output area, or *Replace my selection*. The last one turns the tool into a text filter: its output replaces the selection (or the whole document) as one undo step, and nothing changes if the tool fails.

### Clear output before running?
Empties the output before the tool starts, so you only see the latest run.

### Use the built-in error parser.
Recognises the error messages of common compilers and interpreters (GCC, Clang, Microsoft, Python, Perl, Rust and others), so you can click an error to go to its line.

<!-- id: tool.customParser -->
### Look for a custom pattern
Uses your own pattern to find file names and line numbers in the output, for tools the built-in parser does not know.

<!-- id: tool.pattern -->
### Pattern
The pattern for an error line: `%f` stands for the file name, `%l` for the line number and `%c` for the column, for example `%f:%l: `. The rest is a regular expression.

<!-- id: tool.test -->
### Testing
Paste a line of the tool's output here to try the pattern.

<!-- id: tool.testResult -->
### Test result
Shows what the pattern found in the line with the caret (file, line and column), or why it did not match.
