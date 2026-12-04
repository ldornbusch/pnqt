<!-- order: 10 -->
# Keyboard shortcuts and commands

Everything you can do from a menu in PN-Qt is a **command**: **Duplicate Line**, **Save All**, **Toggle Night Mode**. You can give any command the shortcut you like, put it on the toolbar, or type its name in the command bar. PN-Qt starts with the same shortcuts as Programmer's Notepad.

## Command ids

Besides its name, every command has a fixed **id**, such as `edit.line.duplicate` for **Duplicate Line** or `file.saveAll` for **Save All**. The name can change (or be translated), the id never does. You meet ids in the command bar, in recorded macros, and when an [AI assistant](ai-assistant.md) runs commands for you. To find a command's id, hover over it on the **Keyboard** page: the tooltip shows it below the description.

## Changing a shortcut

Shortcuts are on **Tools > Options > General > [Keyboard](../options/general.keyboard.md)**. The list shows every command grouped by menu, with its current shortcuts; commands you have changed are shown in bold.

### Tutorial: Duplicate Line on Ctrl+Shift+D

1. Open **Tools > Options** and type `duplicate` in the search box at the top. Pick **Duplicate Line** from the results; the **Keyboard** page opens with the command selected.
2. Click in the **Assign Shortcut** field and press Ctrl+Shift+D.
3. If another command already uses that key, the page says which one. Clicking **Add** moves the shortcut over to your command.
4. Click **Add**, then **OK**.

To take a shortcut away, select it under **Current Shortcuts** and click **Remove**. **Reset Command** gives one command its original shortcuts back, and **Reset All Shortcuts** does it for all of them. The Options search box also finds commands by their shortcut: type `Ctrl+D` to see what it does.

## The command bar

The command bar is a one-line box at the bottom of the document window where you type instead of hunting through menus. Press Alt+X (**Tools > Command Mode**) to jump into it; to have it always visible, tick **Enable Command Bar** in **Tools > Options > General > [Interface](../options/general.interface.md)**. See [Command bar](../windows/command-bar.md).

| Type | Does |
|---|---|
| `duplicate` | Shows matching commands as you type; Enter runs the one you pick |
| `:42`, `:$` | Goes to line 42, or to the last line |
| `/FIXME`, `?FIXME` | Finds the next or previous `FIXME` (a [regular expression](regular-expressions.md)) |
| `s/colour/color/g` | Replaces every `colour` with `color` in the selection, or in the whole document if nothing is selected. Without `g` only the next one; add `i` to ignore case |
| `w`, `q`, `wq` | Saves, closes, or saves and closes the document |
| `e notes.txt` | Opens a file, relative to the current document's folder |

Up and Down bring back earlier lines; Esc returns to the text. Your tools and scripts can be run from here by name too.

## The toolbar

**Tools > Customize Toolbar...** ([Customize Toolbar](../dialogs/customize-toolbar.md)) chooses which commands have a button. Pick one on the left (the filter box helps) and click **Add**; **Move Up** and **Move Down** set the order, and separators group the buttons. **Reset** brings back PN's standard toolbar. Hovering over any button shows what it does and its shortcut.

## Recording a series of commands

If you repeat the same few steps often, record them once: choose **Tools > Record Script**, do the steps, choose **Tools > Stop Recording**, and give the macro a name. It then sits in the **Scripts** pane and replays with a double-click. See [Tools, scripts and macros](tools-and-scripts.md).

## Good to know

Your shortcuts are kept in your settings folder and survive updates. The shortcuts of your own tools are set in the tool itself (**Tools > Add Tools...**), not on the **Keyboard** page. Every menu item shows its shortcut next to it, so the menus are the quickest way to learn them.
