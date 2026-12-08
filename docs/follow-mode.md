# Follow Mode and Fading Change Highlights

## Purpose
Replace `tail -f` inside the editor, and make changes that arrive from outside (logs, generators, `git pull`, AI edits) visible without reading timestamps or opening a diff. New or changed content is highlighted and then **fades back to normal** over a few seconds: the fade works as a visual timestamp.

Two features share one fade engine:
1. **Follow mode**: live view of a growing file (logs).
2. **Fading reload**: when an open file changes on disk, only the changed lines light up and fade.

---

## 1. Follow mode

### Entry points
- View → **Follow File** (toggle), shortcut `Ctrl+Shift+F12` (configurable).
- Context menu on a document tab / title bar → Follow File.
- File Browser / Projects context menu → **Open and Follow**.
- Command line: `pnqt --follow /var/log/syslog`.
- MCP: `follow_file(path, on=true)`.

### Behaviour
- **Watching**: `QFileSystemWatcher` for instant notification; fallback polling (default 500 ms, configurable) for network mounts, FUSE, distrobox/container mounts and files where notifications are unreliable. Polling compares size + mtime.
- **Incremental read**: remember the last read offset; read only new bytes; append to the buffer. Never reload the whole file while following.
- **Partial lines**: an incomplete last line (no newline yet) is shown and completed in place when the rest arrives.
- **Encoding**: keep the detected encoding; new bytes decoded with it. Invalid sequences shown as replacement characters, never block.
- **Auto-scroll**:
  - If the caret/view is at the end → keep scrolling to the end.
  - If the user scrolled up → stop scrolling; show a floating marker at the bottom: **"▼ 23 new lines"**. Click or `End` jumps down and resumes auto-scroll.
- **Pause / Resume** (`Pause` key or toolbar button): freeze the view; new data is still read and counted in the marker; on resume the buffered lines are appended (and fade in). At most `max lines` are held (100 000 without a limit); without a limit a note says how many were dropped.
- **Read-only while following**: buffer is read-only; a lock icon and "Following" appear in the status bar. Turning Follow off makes it editable again (with the normal "file changed on disk" rules).
- **Truncation / rotation**:
  - File shrinks (e.g. `> file`, logrotate copytruncate) → insert a separator line `— file truncated 15:42:07 —` and continue from offset 0.
  - File replaced (inode changed, rename-rotation) → separator `— file replaced 15:42:07 —`, reopen the new file at the same path.
  - File deleted → separator `— file deleted —`, keep waiting for it to reappear.
  - Unix keeps the followed file open, so before those two separators the rest of the old file (written since the last check) is read. Windows does not: a file another program holds open can't be renamed or deleted there, which would block the rotation.
  - Separators and notes carry an invisible line marker (`FollowNoteMarker`): the filter always shows them and never counts them; a log line that merely starts with "— " is an ordinary line.
  - Option: **Clear on truncate** instead of separator.
- **Size cap**: optional max lines in the buffer (default off; e.g. 100 000). Oldest lines dropped from the top, with a note in the first line.
- **Start position**: option to open at the end, showing only the last N lines (default 1000), like `tail -n`.

### Log display
- A **Log** scheme (TOML) with styles for timestamps, levels (TRACE/DEBUG/INFO/WARN/ERROR/FATAL), IP addresses, paths, quoted strings, and common formats (syslog, journalctl text, Apache/nginx, JSON lines). Auto-selected for `*.log`, `/var/log/*`, and files opened with `--follow`.
- **Highlight patterns** (per document, saved per path): user regex → colour, e.g. `error|exception` red, `user=alice` yellow.
- **Filter** (toolbar field): show only matching lines (regex or plain); non-matching lines are hidden, not removed. Count shown as "312 / 18 040 lines". The "new lines" marker counts only matching lines.
- Bookmarks and Find work as usual while following.

---

## 2. Fading reload (any open file)

When a file open in the editor changes on disk and is reloaded (automatically, or after the user confirms):
1. Run the diff engine (same as the Diff Result window) between the old buffer and the new content.
2. Reload, keeping caret, selection, scroll position and folds mapped through the diff.
3. **Changed and inserted lines** get the fade highlight; **deleted** spots get a thin marker line in the margin that fades too.
4. The overview bar next to the scrollbar shows ticks for changes that are off-screen; they fade with the lines.
5. Status bar: "Reloaded: 4 changes (+12 −3)". Clicking it opens the full Diff Result window (old vs new).

Typical sources: code generators, formatters run from Tools, `git checkout`/`pull`, other editors, and **AI edits through MCP**. For MCP edits, the AI can request the same fade on the lines it changed, even without a disk reload.

Rules for unsaved buffers stay as in PN (Confirmations page): if the buffer has unsaved edits, ask before reloading; the fade only applies after reload.

---

## 3. Fade engine (shared)

- Implemented with a dedicated Scintilla **indicator** (full-line background box) whose alpha is stepped down over time. One timer for the whole application (e.g. 30 fps while anything is fading, stopped when nothing is), not one per line.
- Each highlighted range stores its start time; alpha = f(age). Ranges are tracked through edits by Scintilla's indicator mechanics.
- Many lines arriving in a burst fade together; continuous streams produce a natural gradient from bright (newest) to faded (older).
- **Settings** (Preferences → Editor → Visual Help → "Change highlights"; searchable via quick search: "fade", "tail", "follow", "log", "reload"):
  - Enable fading highlights (on)
  - Fade duration: 1–30 s (default 4 s)
  - Highlight colour (from theme: `change.new` in light and night themes)
  - Starting intensity (default 60 %)
  - Follow mode: poll interval, start with last N lines, max lines, clear on truncate
  - Respect "reduce motion": if the OS/desktop asks for reduced motion, use a static highlight that disappears after the duration instead of fading.
- Cost: no work when nothing is fading; redraw only visible lines.

## 4. MCP tools
- `follow_file(path, on)` and `get_new_lines(path, since_offset)`, so an AI can watch a build or server log with the user.
- `highlight_changes(window, ranges, duration)`: show the fade on lines the AI just changed.
- Reload diffs are exposed via the existing `diff_files` tool.

## 5. Milestone
Fits after stage 3 (needs the diff engine and docks) — implement as **stage 3b**:
1. Fade engine + settings.
2. Fading reload for changed files.
3. Follow mode (watching, incremental read, auto-scroll, marker, pause, rotation).
4. Log scheme, highlight patterns, filter.
5. MCP tools.

## Related: overlay diff and window transparency
The **overlay diff** (old and new text layered, with a transparency slider) is finished and **stays** as a view option of the Diff Result window, next to side-by-side and unified. The side-by-side view remains the default; the overlay works best for small, line-aligned changes.

Transparency is also useful for **arranging overlapping MDI windows**: a window can be made semi-transparent so the one behind it stays readable, e.g. a log in Follow mode floating over the code it relates to.
- Per-window opacity (window menu / title-bar context menu, and a slider in the window's system menu), remembered per window in the session.
- Option: **fade inactive windows** to a set opacity; the active window is always fully opaque.
- Possible extra: hold a key (e.g. `Ctrl+Alt`) to temporarily make the active window see-through and peek at what's behind it.
- Implementation note: inside the MDI area this is done by painting, not by OS window opacity, so it works on X11 and Wayland alike; check redraw cost with large Scintilla buffers.
- Fading highlights (above) and window transparency use separate settings, so either can be turned off.
