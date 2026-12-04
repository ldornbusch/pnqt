<!-- ui: editor.commandBar -->
# Command bar

The command bar is a line at the bottom of a document window where you type commands instead of reaching for the mouse, a little like the command line of vi. **Tools > Command Mode** (Alt+X) jumps into it. With **Options > Interface > Enable Command Bar** it stays visible in every window; otherwise it appears for one command and goes away again. More in [Keyboard and commands](../guides/keyboard-and-commands.md).

<!-- id: commandBar.edit, commandBar.message -->
### Typing a command
Type a command and press Enter; Up and Down bring back earlier commands, and Esc returns to the text. The message beside it then shows what the command did, or in red why it did not work.

## What you can type

### Any command by name
Type part of a menu command's name, such as `duplicate` or `word wrap`, and pick it from the list; your tools and scripts are in the list too. If only one command fits what you typed, Enter runs it straight away.

### Going to a line and finding text
`:42` goes to line 42 and `:$` to the last line. `/text` finds the next match of `text` and `?text` the previous one; `/` alone finds the same again. The text is a [regular expression](../guides/regular-expressions.md), and case matters.

### s/old/new/
Replaces the next `old` after the caret with `new`. Add `g` at the end to replace all of them in the selection (or in the whole document if nothing is selected), and `i` to ignore case: `s/colour/color/gi`. Start with `%` to always work on the whole document.

### Saving, closing and opening files
`w` saves the document, `q` closes it, and `wq` (or `x`) does both. `e file` opens a file; a name without a folder is looked for next to the current document.
