<!-- order: 5 -->
# Tools, scripts and macros

PN-Qt can run other programs for you: a compiler, a linter, a formatter, a little script that sorts lines. There are three ways, depending on what you want:

| | What it does | Where you find it |
|---|---|---|
| **Tool** | Runs a program with the current file, line or word on its command line; its messages go to the **Output** pane | **Tools** menu, with an optional shortcut |
| **Filter script** | Gets the selection (or the whole document) as input; what it prints replaces the selection | [Scripts pane](../panes/scripts.md), **Tools > Scripts** |
| **Macro** | Repeats commands and typing you recorded | **Scripts** pane, **Tools > Scripts** |

## Tools

Tools are set up in **Tools > Add Tools...** ([Tools dialog](../dialogs/tools.md)). The **Scheme** box at the top chooses the list you edit. Tools under **(None - Global Tools)** are always in the **Tools** menu. Tools under a scheme such as *C / C++* or *Python* appear only when the active document uses that scheme, so a *Build* tool for C++ and one for Python can share a name and shortcut. Tools under **(None - All Projects)** and the project types appear only while a project is open.

In the tool's **Command** and **Parameters** you can use placeholders that are filled in when the tool runs. The list under **Special Symbols** in the dialog shows all of them; double-click one to insert it. The ones you need most:

| Symbol | Becomes, for `/home/anna/src/main.cpp` |
|---|---|
| `%f` | the file name: `main.cpp` |
| `%d` | the folder: `/home/anna/src/` |
| `%n` | the name without extension: `main` |
| `%l`, `%c` | the line and column of the cursor |
| `%w` | the word at the cursor |
| `%p`, `$(ProjectPath)` | the active project file, its folder |
| `%?` | asks you for extra parameters each time the tool runs |

On the **Console I/O** tab you choose whether the output is captured, and where: the main **Output** pane, the window's own output, or **Replace my selection**. The built-in error parser recognises compiler messages from GCC, Clang, Microsoft and others, so double-clicking an error in the [Output pane](../panes/output.md) jumps to the file and line. For other programs, give a custom pattern such as `%f:%l:`.

### Tutorial: a "Compile" tool for C

1. Open **Tools > Add Tools...**, choose the scheme *C / C++* and click **Add**.
2. Set **Name** to `Compile`, **Command** to `gcc`, **Folder** to `%d` and **Parameters** to `-Wall -o %n %f`.
3. Click in **Shortcut** and press Ctrl+F7. Set **Save** to **Current File**, so the file is saved before every run.
4. Click **OK** twice. Open a `.c` file and press Ctrl+F7: the compiler's messages appear in the **Output** pane, and a double-click on an error takes you there.

If a tool hangs, **Tools > Stop Tools** (Ctrl+Shift+K) ends it.

## Filter scripts

A filter script is any small program that reads text and prints text. Put it in the scripts folder (right-click in the **Scripts** pane and choose **Open Scripts Folder**), or let PN-Qt make one: **New Script...** in the same menu creates a ready-to-edit example. Subfolders show up as groups. Scripts ending in `.py`, `.sh`, `.pl`, `.rb`, `.js`, `.lua` or `.php` run with the matching interpreter, so they don't need to be executable.

To use one, select some text and double-click the script in the **Scripts** pane, or pick it in **Tools > Scripts**. If the script fails, the document stays as it was and the error appears in the **Output** pane. Undo (Ctrl+Z) takes back a script's change.

### Example: sort lines and remove duplicates

```python
#!/usr/bin/env python3
# pnqt-name: Sort unique
import sys
lines = sys.stdin.read().splitlines()
print("\n".join(sorted(set(lines))))
```

The optional header lines change what the script gets and where its output goes: `pnqt-input:` takes `selection`, `document` or `none`, and `pnqt-output:` takes `replace`, `insert` (at the cursor), `new` (a new document), `output` (the Output pane) or `none`.

You can also turn the document you are editing into a script with **Edit > Use As Script**.

## Recording a macro

1. Choose **Tools > Record Script**. The status bar shows a red **● REC**.
2. Do the edits once: type, move the cursor, use menu commands such as **Duplicate Line**.
3. Choose **Tools > Stop Recording** and give the macro a name.

The macro appears in the **Scripts** pane under **Recorded**; double-click it to play it back in the active document.

## Good to know

Tools from Programmer's Notepad can be copied over: PN-Qt reads and writes the same `UserTools.xml` in its settings folder. A tool gets its shortcut in its own dialog; menu commands get theirs in **Tools > Options > General > Keyboard**, see [Keyboard and commands](keyboard-and-commands.md).
