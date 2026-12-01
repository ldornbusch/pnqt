# Session Restore ("Hot Exit")

## Status
- Stage 1 done: `src/session/` (SessionStore: files, atomic writes, .bak, lock; SessionManager: capture/restore), `EditorChild::sessionState()`. Main window geometry and panes, MDI geometry/state/z-order/tab order/active window, splits, per-document scheme, encoding, line endings, read-only, view options, minimap, transparency, individual output, caret/selections (multiple, rectangular), first line, horizontal scroll, zoom, folds, bookmarks; Diff Result windows (recomputed); projects. Migrates the old pnqt.ini lists.
- Stage 2 done: unsaved and untitled text in `buffers/<id>.txt` (byte-exact editor text; encoding and line endings in session.json), base file fingerprint, optional undo history (`<id>.undo`, Scintilla's undo serialisation), quit without prompts, File > Exit and Discard Unsaved, unused buffer files deleted on each save. Options > General > Session: Restore previous session on start, Keep unsaved changes on exit without asking, Store undo history.
- Stage 3 done: autosave every N seconds (Options > General > Session, default 30, 0 = only on quit) in a background thread, only when something changed and only the buffers whose text changed (`EditorChild::contentVersion()`); documents above the size limit (default 50 MB) are kept only on quit, with a status-bar note. `session.lock` (pid + host): left behind -> crash detected, the last autosave is restored and the status bar says "Recovered N unsaved documents after an unexpected exit"; held by a running PN-Qt -> this one runs without a session.
- Stage 4 done: a dirty buffer whose file changed on disk since the edits started comes back with a warning icon on its tab and an info bar "File changed on disk since your edits" (Compare = Diff Result of your text vs the disk, Keep Mine, Load Disk Version = one undo step, so Undo brings your text back). A missing file with unsaved text comes back with its text and a bar (Save / Save As...). A missing clean file becomes a greyed placeholder "[not found]" with Locate... / Close, keeps its saved state, and loads when activated once the path exists again (unreachable mounts); Options > General > Session can leave missing files out instead. The fading reload highlights wait for follow mode.
- Stage 5 done: File > Sessions (Save Session As..., Open Session..., Close Session, recent sessions; ids `file.session.save_as`, `file.session.open`, `file.session.close`); command line `--session NAME` (own window), `--no-session` (nothing restored or saved), `--new-session` (starts empty, saves over the session on quit; the old one stays as `session.json.bak`); MCP `get_session`, `save_session`, `open_session`; option Restore Find Results (off, up to 5000 matches). Lazy loading: clean documents are restored without their text, which loads when the window is shown or used (status updates are coalesced so showing the main window loads only the active one); 50 documents take about 0.7 s to first paint instead of 6 s. Close Session continues without a session, so nothing overwrites the session files.
- Find history, File Browser folder and night mode were already kept in pnqt.ini/options and stay there (they are per user, not per session).

## Purpose
Quitting PN-Qt never asks "Save changes?" and never loses anything. On the next start the app comes back exactly as it was left: same windows, same layout, same text, including unsaved and untitled buffers. This replaces PN's *Remember open files/projects* option (General page) with a superset.

## What is stored

### Application
- Main window geometry, maximized/fullscreen state, screen (best effort on Wayland: size + maximized only, no position).
- Dock layout (`QMainWindow::saveState`), floating dock geometry (best effort on Wayland), toolbar visibility.
- Open projects/workspace, Projects tree expansion, File Browser folder.
- Find/Replace/Find in Files history and current options; Find Results contents (optional, off by default).
- Night mode manual override, active scheme overrides.

### MDI area
- Window mode: tabbed or windowed; for windowed: each child's geometry, minimized/maximized, z-order.
- Active window, tab order (incl. "tab order by recent use").
- Split views (horizontal/vertical) and split position.
- Per-window opacity (from follow-mode.md), Overlay session pairs (restored stopped, not active).

### Each document
- Path (or *untitled N*), scheme, encoding, line endings, read-only flag.
- Caret, selection(s) incl. multiple carets/rectangular, first visible line, horizontal scroll, zoom.
- Folds, bookmarks, word wrap, minimap on/off.
- Follow mode on/off + filter + highlight patterns (follow resumes on restore, reading only new bytes) — once follow mode exists.
- **Unsaved content**: if the buffer is dirty or untitled, its full text is saved to the session store, plus the undo history (optional, see settings).
- Diff Result windows: the two sources and view mode; recomputed on restore (not stored as text).

## Storage
```
<config>/sessions/
  default/
    session.json        # everything above except buffer text
    buffers/<uuid>.txt  # text of dirty/untitled buffers (stored byte-exact)
    buffers/<uuid>.undo # optional serialized undo stack
```
- JSON (not TOML) because it is machine-written and nested; versioned (`"version": 1`) with a migration step.
- **Atomic writes**: write to `*.tmp`, fsync, rename. Previous `session.json` kept as `session.json.bak`.
- Buffer files are deleted when the buffer is saved or closed.
- Base file fingerprint for each dirty buffer: path, size, mtime, hash of the on-disk file at the time the edit started.

## When it is saved
1. **On quit** (File → Exit, window close, `SIGTERM`, session logout via `QGuiApplication::commitDataRequest`/`saveStateRequest`): save everything, then quit without prompts.
2. **Periodic autosave** (default every 30 s, only when something changed, background thread for buffer text): this is also **crash recovery**. A crash loses at most the last interval.
3. Explicit File → Save Session As… / Open Session… (named sessions).

Large buffers: dirty buffers above a size limit (default 50 MB) are saved only on quit, not periodically, and a status-bar note says so.

## Restore on start
- **Fast path (lazy loading)**: build window/layout skeleton from `session.json`, load the **active document and visible documents only**; other tabs are placeholders that load their file/buffer on first activation. Scheme lexing of hidden documents is deferred too.
- **File changed on disk since quit**:
  - Clean buffer → just load the new content; if the restore fingerprint differs, show the *fading reload* highlights (follow-mode.md §2, if implemented) so the user sees what changed.
  - Dirty buffer whose base file changed → restore the user's text, mark the tab with a warning icon and show an info bar: "File changed on disk since your edits — Compare / Keep mine / Load disk version". Compare opens the Diff Result window.
- **File missing** → restore buffer if it had unsaved text (as dirty, path kept); otherwise keep a greyed tab "File not found — Locate… / Close" (option: drop silently).
- **Unreachable mount** (network/FUSE) → same placeholder, retried on activation.
- **Crash detected** (lock file `session.lock` left behind) → restore from the last autosave and show "Recovered N unsaved documents after an unexpected exit".
- Command-line files are opened **in addition** to the session (`pnqt file.c`), unless `--no-session`.

## Multiple instances
- With *allow multiple instances* off (default): a second launch hands its files to the running instance; one session.
- With it on: the first instance owns `default`; later instances run without a session unless started with `--session <name>`. A session is locked by one instance at a time.

## Commands and UI
- File → **Sessions** submenu: Save Session As…, Open Session…, recent sessions, Close Session (closes all, starts empty, keeps session files).
- File → Exit keeps the hot-exit behaviour; **File → Exit and Discard Unsaved** (`file.exit.discard`) asks once and quits without storing dirty buffers.
- Close of a single dirty window still asks Save/Don't save/Cancel as in PN (hot exit only applies to quitting).
- Command line: `--no-session`, `--session <name>`, `--new-session`.
- Command ids: `file.session.save_as`, `file.session.open`, `file.session.close`, `file.exit.discard` (registered via `MainWindow::cmd`, with tooltips per the tooltip rule).

## Settings
Declared in the settings registry → Preferences → General → General → group "Session" (quick search: "session", "restore", "hot exit", "remember", "autosave", "crash"):
- Restore previous session on start (on) — replaces *remember open files/projects*; migrate the old value.
- Keep unsaved changes on exit without asking (on). Off = PN behaviour (ask per file).
- Autosave session every N seconds (30; 0 = only on quit).
- Store undo history (off — costs disk space).
- Max size of an unsaved buffer stored periodically (50 MB).
- Missing files: keep placeholder tab / drop.
- Restore Find Results (off).

## MCP
Add to the existing MCP server: `get_session()` returns the open windows/documents (no buffer text); `save_session(name)`, `open_session(name)`.

## Tests
- `tst_session`: round trip (open, edit, split, move windows → save → new MainWindow restores identically), untitled + dirty buffers, encodings/line endings preserved byte-exact, file-changed-on-disk paths, missing file, corrupt JSON falls back to `.bak`, crash lock recovery, migration from version 0.
- Startup check: 50 documents: lazy loading, about 0.7 s (`--startup-time`, release build; an empty session is about 0.22 s).

## Implementation order
Stages 1–5 are done, so everything this needs exists (Diff Result window, settings registry, MCP server). Steps:
1. session.json for layout + clean files (replaces remember open files).
2. Dirty/untitled buffers, atomic writes, quit without prompts.
3. Periodic autosave + crash recovery.
4. Changed-on-disk handling (conflict bar + Diff; fading highlights once follow-mode's fade engine exists).
5. Named sessions, CLI options, settings registry entries, MCP tools.
