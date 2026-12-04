<!-- ui: editor.commandBar -->
# Command bar

A line at the bottom of a document window where you type commands instead of reaching for the mouse, a little like the command line of vi. Tools > Command Mode (Alt+X) jumps into it. With Options > Interface > "Enable Command Bar" it stays visible in every window; otherwise it appears for one command and goes away again. More in [Keyboard and commands](../guides/keyboard-and-commands.md).

<!-- id: commandBar.edit -->
### Command
Type a command and press Enter. Up and Down bring back earlier commands, and Esc returns to the text.

<!-- id: commandBar.message -->
### Message
Shows what the command did, or in red why it did not work.

## What you can type

### Any command by name
Type part of a menu command's name, such as `duplicate` or `word wrap`, and pick it from the list. Your tools and scripts are in the list too. If only one command fits what you typed, Enter runs it straight away.

### :42
Goes to line 42; `:$` goes to the last line.

### /text and ?text
Finds the next match of `text`, or the previous one with `?`. The text is a [regular expression](../guides/regular-expressions.md) and case matters; `/` alone finds the same again.

### s/old/new/
Replaces the next `old` after the caret with `new`. Add `g` at the end to replace all of them in the selection (or in the whole document if nothing is selected), and `i` to ignore case: `s/colour/color/gi`. Start with `%` to always work on the whole document.

### w, q, wq
`w` saves the document, `q` closes it and `wq` (or `x`) does both.

### e file
Opens a file. A name without a folder is looked for next to the current document.
