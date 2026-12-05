<!-- ui: prefs.page.editor.visualHelp -->
# Visual Help

**Tools > Options > General > Visual Help** turns on the aids the editor draws around your text: guides, folding, highlighting and markers for long lines. Changes show at once in every open window.

<!-- id: editor.indentGuides, editor.folding, editor.highlightWord -->
### Guides, folding and word highlighting
**Show Indentation Guides** draws thin dotted lines at each indentation level, and **Folding enabled for supporting schemes** shows the fold margin, where you collapse functions, blocks and comments. **Highlight all instances of selected word** marks the other places a selected whole word appears in the document.

<!-- id: editor.highlightLine, editor.highlightLineBlend, editor.highlightLineAlpha -->
### Current line
**Highlight current editor line** gives the line with the caret a background colour, set under **Fonts and Colours > Base Style Settings > Current line**. **Blend highlight colour** draws it see-through, so that a selection stays visible, and **Alpha** sets how strong it is, from 0 (invisible) to 255 (solid).

<!-- id: editor.markCharacters -->
### Mark characters
**Mark characters** marks characters you can't tell apart from others or can't see at all: with **Suspicious ones**, non-breaking spaces, curly quotes and dashes in code, Cyrillic or Greek letters inside Latin words, control characters and invalid bytes get a coloured box, and invisible ones such as a zero-width space show as small labels (**ZWSP**). **All non-ASCII characters** marks every character beyond plain ASCII. See [Looking at the bytes](../guides/byte-view.md).

<!-- id: editor.paddingTop, editor.paddingBottom, editor.longLines, editor.longLineColumn -->
### Line padding and long lines
**Line Padding** adds space above (**Top**) and below (**Bottom**) each line, in pixels. **Long Line Helpers** mark lines that run past the **Rightmost Column** (76 by default), either with a vertical line at that column or with a different background for the text beyond it.

<!-- id: editor.fade, editor.fadeSeconds, editor.fadeIntensity, editor.fadeSmooth -->
### Change highlights
With **Highlight lines changed from outside** on, lines that change without you typing them (a reload of a file changed on disk, new lines in a followed log, an edit by the AI assistant) light up and fade back to normal, so you see at a glance what is new; a thin red line marks where lines were removed. **Fade duration** sets how long that takes (1 to 30 seconds) and **Starting intensity** how strong the highlight starts. Turn **Fade smoothly** off for less motion: the highlight then stays the same and disappears at the end.

<!-- id: follow.pollMs, follow.startLines, follow.maxLines, follow.clearOnTruncate -->
### Follow File
These settings are for **View > Follow File**. **Check the file every** sets how often the file is looked at besides the change notifications, which don't arrive on network and container mounts. **Start with the last** sets how many lines are shown at the start (0: the whole file), **Keep at most** drops the oldest lines from the top beyond that many (0: no limit), and **Clear the window when the file is truncated** starts over with an empty window instead of adding a separator line. See [Following log files and changes](../guides/follow-mode.md).
