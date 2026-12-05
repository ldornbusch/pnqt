<!-- ui: dialog.highlightPatterns -->
# Highlight Patterns

Colours the lines of a followed file that match patterns, so the lines you care about stand out while the log scrolls by: `error|exception` in red, `user=alice` in yellow. Open it with **Highlights...** in the bar of a window in **View > Follow File**; the patterns are saved for that file and come back the next time you follow it. See [Following log files and changes](../guides/follow-mode.md).

![The Highlight Patterns dialog](../images/dialogs/highlight-patterns.png)

<!-- id: highlightPatterns.table, highlightPatterns.add, highlightPatterns.remove -->
### Patterns and colours
Each row is a pattern and its colour. Patterns are [regular expressions](../guides/regular-expressions.md) and ignore case; a line takes the colour of the first pattern that matches it. **Add** adds a row to type a pattern into, the colour button next to it picks another colour, and **Remove** deletes the selected row.
