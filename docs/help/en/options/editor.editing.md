<!-- ui: prefs.page.editor.editing -->
# Editing

Tools > Options > General > Editing: how the caret moves and scrolls, multiple selections, and automatic indentation. Changes show at once in every open window.

## Auto-scroll caret position limits

<!-- id: editor.caretSlopX -->
### Horizontal
How close, in pixels, the caret may come to the left or right edge before the view scrolls sideways. A larger value keeps more text visible around the caret.

<!-- id: editor.caretSlopY -->
### Vertical
How many lines the caret keeps from the top and bottom of the window before the view scrolls. Raise it to always see a few lines of context above and below.

<!-- id: editor.caretStrict -->
### Strictly enforce the auto-scroll positioning
Keeps the caret out of these margins at all times, scrolling as you move. When off, the caret may move into them and the limits only apply when the view has to scroll anyway.

## Editing

<!-- id: editor.blockCaret -->
### Display block caret instead of line
Shows the caret as a block over the character instead of a thin line.

<!-- id: editor.multipleSelection -->
### Allow multiple selections
Lets you add more selections with Ctrl+click or Ctrl+drag, to edit several places at once.

<!-- id: editor.multipleTyping -->
### Allow typing into multiple caret points
What you type goes to every caret and selection, not just the main one.

<!-- id: editor.virtualSpace -->
### Allow caret to be placed outside current text bounds
Lets you click or move the caret past the end of a line; typing there fills the gap with spaces. Rectangular selections can then also reach beyond short lines.

## Indentation

<!-- id: editor.autoIndent -->
### Automatic indentation
What Enter does with the indentation of the new line: nothing, keep the indentation of the line above, or the smart choice. Smart also indents one step after an opening bracket (and after a colon in Python), and lines up a closing brace with its opening line.
