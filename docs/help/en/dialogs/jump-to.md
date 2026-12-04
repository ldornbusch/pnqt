<!-- ui: dialog.jumpTo -->
# Jump To

**Edit > Jump To** (Alt+G) lists the functions, classes, variables and other definitions of the current document, so you can get to one by typing part of its name. The list comes from ctags (**Tools > Options > Tools > Tags**); the [Tags pane](../panes/tags.md) shows the same as a tree.

![The Jump To dialog](../images/dialogs/jump-to.png)

<!-- id: jumpTo.filter, jumpTo.list -->
### Finding and jumping
Type part of a name to narrow the list, best matches first; letters in the right order are enough, so `gtd` finds `gotoDefinition`. Each entry shows the class or other parent it belongs to, an icon for its kind and its line, and hovering shows the full signature. Up and Down move through the list while you type, and Enter, a double-click or **OK** jumps there.
