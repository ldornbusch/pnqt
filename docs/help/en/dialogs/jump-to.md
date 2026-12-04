<!-- ui: dialog.jumpTo -->
# Jump To

![The Jump To dialog](../images/dialogs/jump-to.png)

**Edit > Jump To** (Alt+G) lists the functions, classes, variables and other tags of the current document, so you can get to one by typing part of its name. The tags come from ctags (**Options > Tools > Tags**); the [Tags pane](../panes/tags.md) shows the same list as a tree.

<!-- id: jumpTo.filter -->
### Jump to
Type part of a name to narrow the list; the best matches come first. Letters in the right order are enough, so `gtd` finds `gotoDefinition`. Up and Down move through the list while you type.

<!-- id: jumpTo.list -->
### Tag list
Each tag is listed with the class or other parent it belongs to, an icon for its kind and its line number. Hover a row to see the full name and signature. Double-click a tag, press Enter or click **OK** to jump there.
