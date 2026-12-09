<!-- ui: dialog.highlightPatterns -->
# Highlight Patterns

Colors the lines of a followed file that match patterns, so the lines you care about stand out while the log scrolls by: `error|exception` in red, `user=alice` in yellow. Open it with **Highlights...** in the bar of a window in **View > Follow File**; the patterns are saved for that file and come back the next time you follow it. See [Following log files and changes](../guides/follow-mode.md).

![The Highlight Patterns dialog](../images/dialogs/highlight-patterns.png)

<!-- id: highlightPatterns.table, highlightPatterns.add, highlightPatterns.remove -->
### Patterns and colors
Each row is a pattern and its color. Patterns are [regular expressions](../guides/regular-expressions.md) and ignore case; a line takes the color of the first pattern that matches it. **Add** adds a row to type a pattern into, the color button next to it picks another color, and **Remove** deletes the selected row.
