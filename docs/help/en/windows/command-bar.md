<!-- ui: editor.commandBar -->
# Command bar

The command bar is a line at the bottom of a document window where you type commands instead of reaching for the mouse, a little like the command line of vi. **Tools > Command Mode** (Alt+X) jumps into it. With **Enable Command Bar** in **Tools > Options > General > Interface** it stays visible in every window; otherwise it appears for one command and goes away again. More in [Keyboard and commands](../guides/keyboard-and-commands.md).

<!-- id: commandBar.edit, commandBar.message -->
### Typing a command
Type a command and press Enter; Up and Down bring back earlier ones, and Esc returns to the text. The message beside the bar shows what the command did, or in red why it didn't work. You can type:

- part of a command's name, such as `duplicate` or `word wrap`, and pick it from the list, which includes your tools and scripts; if only one fits, Enter runs it straight away.
- `:42` to go to line 42, or `:$` for the last line.
- `/text` to find the next match and `?text` the previous one; `/` alone finds the same again. The text is a [regular expression](../guides/regular-expressions.md), and case matters.
- `s/old/new/` to replace the next `old` after the caret. Add `g` to replace all of them in the selection, or in the whole document without one, and `i` to ignore case, as in `s/colour/color/gi`; start with `%` to always work on the whole document.
- `w` to save, `q` to close, `wq` or `x` for both, and `e file` to open a file, looked for next to the current document if you give no folder.
