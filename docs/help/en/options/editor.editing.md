<!-- ui: prefs.page.editor.editing -->
# Editing

**Tools > Options > General > Editing**: how the caret moves and scrolls, multiple selections, and automatic indentation. Changes show at once in every open window.

## Auto-scroll caret position limits

<!-- id: editor.caretSlopX, editor.caretSlopY, editor.caretStrict -->
### How close the caret comes to the edge
**Horizontal** sets how close, in pixels, the caret may come to the left or right edge before the view scrolls sideways, and **Vertical** how many lines it keeps from the top and bottom. Raise them to always see more text around the caret. **Strictly enforce the auto-scroll positioning** keeps the caret out of these margins at all times, scrolling as you move; when it is off, the caret may move into them and the limits only apply when the view has to scroll anyway.

## Editing

<!-- id: editor.blockCaret -->
### Display block caret instead of line
Shows the caret as a block over the character instead of a thin line.

<!-- id: editor.multipleSelection, editor.multipleTyping -->
### Multiple selections
**Allow multiple selections** lets you add more selections with Ctrl+click or Ctrl+drag, to edit several places at once. With **Allow typing into multiple caret points**, what you type goes to every caret and selection, not just the main one.

<!-- id: editor.virtualSpace -->
### Allow caret to be placed outside current text bounds
Lets you click or move the caret past the end of a line; typing there fills the gap with spaces. Rectangular selections can then also reach beyond short lines.

## Indentation

<!-- id: editor.autoIndent -->
### Automatic indentation
What Enter does with the indentation of the new line: nothing, keep the indentation of the line above, or the smart choice. Smart also indents one step after an opening bracket (and after a colon in Python), and lines up a closing brace with its opening line.
