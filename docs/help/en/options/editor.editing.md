<!-- ui: prefs.page.editor.editing -->
# Editing

**Tools > Options > General > Editing** sets how the caret moves and scrolls, whether you can edit with several selections at once, and how new lines are indented. Changes show at once in every open window.

<!-- id: editor.caretSlopX, editor.caretSlopY, editor.caretStrict -->
### Auto-scroll caret position limits
**Horizontal** sets how close, in pixels, the caret may come to the left or right edge before the view scrolls sideways, and **Vertical** how many lines it keeps from the top and bottom; raise them to always see more text around the caret. **Strictly enforce the auto-scroll positioning** keeps the caret out of these margins at all times; without it, the limits only apply when the view has to scroll anyway.

<!-- id: editor.blockCaret, editor.multipleSelection, editor.multipleTyping, editor.virtualSpace -->
### Caret and selections
**Display block caret instead of line** shows the caret as a block over the character. **Allow multiple selections** adds selections with Ctrl+click or Ctrl+drag, and with **Allow typing into multiple caret points** what you type goes to all of them. **Allow caret to be placed outside current text bounds** lets the caret go past the end of a line, filling the gap with spaces when you type, and lets rectangular selections reach beyond short lines.

<!-- id: editor.autoIndent -->
### Automatic indentation
Sets what Enter does with the indentation of the new line: nothing, keep the indentation of the line above, or the smart choice, which also indents one step after an opening bracket (or a colon in Python) and lines up a closing brace with its opening line.
