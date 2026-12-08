<!-- order: 11 -->
# Following log files and changes

Some files change while you look at them: a server log, a build log, a file a generator or an AI agent rewrites. PN-Qt shows such changes live and lights up what is new, so you see at a glance what happened.

## Follow File

**View > Follow File** (Ctrl+Shift+F12) turns the active window into a live view of its file, like `tail -f`: new lines appear at the bottom as they are written, and the window scrolls along. You can also choose **Open and Follow** in the right-click menu of the [File Browser](../panes/file-browser.md) and the [Projects pane](../panes/projects.md), or start PN-Qt with `pnqt --follow /var/log/syslog`.

A bar above the text shows which file is followed. While following, the document is read-only and the status bar says **Following**; **Stop Following** in the bar, or the menu command again, loads the whole file as a normal document you can edit. Large files start with their last 1000 lines; the first line then says that earlier lines are not shown.

## Reading while it grows

New lines light up and fade back to normal, so a burst of messages stands out. As long as the view shows the end of the file, it keeps scrolling. Scroll up to read something and the view stays put; a marker at the bottom counts the new lines below (**▼ 23 new lines**). Click it or press End to jump down and keep following.

**Pause** in the bar (or the Pause key) freezes the view, for example to select and copy a message. The file is still read and the marker counts what came in; **Resume** adds those lines at once. At most as many lines are held back as the window keeps (100,000 without a limit); a note says if any were dropped.

## Finding your way in a log

Log files get the **Log File** scheme, which colours timestamps, levels (INFO, WARN, ERROR, FATAL ...), IP addresses, URLs, paths and quoted strings in common formats: syslog, journal text, Apache and nginx access logs and JSON lines. The **Filter lines** field in the bar shows only the lines that contain its text (case is ignored; with **.\*** it is a regular expression); the other lines are hidden, not removed, and the bar shows how many are shown, for example **312 / 18 040 lines**. While a filter is set, the marker counts only matching new lines. **Highlights...** colours lines that match patterns of your own ([Highlight Patterns](../dialogs/highlight-patterns.md)).

## Rotation, truncation and deleted files

Log files get rotated: renamed and replaced by a new file, or cut back to nothing. PN-Qt notices both and puts a separator line into the window, such as `— file truncated 15:42:07 —` or `— file replaced 15:42:07 —`, and goes on with the new content. On Linux, lines written to the old file just before it was renamed or deleted are shown first. When the file is deleted, a separator says so and PN-Qt waits for it to come back.

## Changed files light up too

The same highlight shows up when an open file is changed by another program and reloaded: only the lines that differ are replaced, your caret and scroll position stay, and the changed lines fade. The status bar says how many changes came in (**Reloaded: 4 changes (+12 −3)**); click it to see the text before and after in a [Diff Result window](../windows/diff-result.md). With **Tools > Options > General > Reload files changed by other programs without asking**, documents without unsaved changes follow their files by themselves; see also [File Changed](../dialogs/file-changed.md).

## Settings

**Tools > Options > General > Visual Help** has the settings: under **Change Highlights**, whether changed lines light up, how long they take to fade and how strong they start (turn off **Fade smoothly** for less motion); under **Follow File**, how often the file is checked (notifications don't arrive on network and container mounts), how many lines to start with, how many to keep at most (older ones are dropped from the top), and whether a truncated file clears the window instead of adding a separator.
