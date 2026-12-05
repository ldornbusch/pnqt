# PN-Qt

**A cross-platform rewrite of [Programmer's Notepad](https://github.com/simonsteele/pn) for Linux and Windows.**

Programmer's Notepad 2.4 is a fast Windows-only editor built on Win32/WTL. It has not been developed since 2017. PN-Qt keeps PN's UI and feature set: the same menus, toolbars, shortcuts, docking panes and options tree. Under the hood it uses Qt 6 and current Scintilla/Lexilla, and it adds a few features PN never had.

> **Status:** in active development. The editor, PN's menus and panes, the Options dialog, the MCP server and "Show me how" are in place; packaging comes next. The built-in help is being written. See the [Roadmap](#roadmap) and the spec in [`docs/pn-qt-spec.md`](docs/pn-qt-spec.md).

| Light mode | Night mode |
|---|---|
| ![PN-Qt in light mode: MainWindow.cpp, CMakeLists.txt with its minimap and a build log tiled, with an ancient legend floating semi-transparently above them](docs/images/screenshot-light.png) | ![PN-Qt in night mode: the same windows with dark editor and window chrome](docs/images/screenshot-night.png) |

*PN-Qt editing its own source: C++ on the left, CMake (with the minimap) and the build log on the right, and an ancient legend floating see-through above them, because real MDI windows can overlap. Night mode switches the editor colours and the window chrome.*

---

## Why

- **PN users moving to Linux** should find every menu item, dialog and option where they expect it.
- **Modern highlighting**: Lexilla lexers cover many more languages, and colours come from shared theme files, so every language supports night mode.
- **Works with AI tools**: a built-in MCP server lets an AI assistant read and edit documents, run project-wide find/replace, show its changes in a diff window, and point at real UI elements to show you how to do something.
- **Fast**: it starts in a fraction of a second, even with a full session.

## Features

### Same as PN 2.4
Everything listed in [`docs/pn-ui-inventory.md`](docs/pn-ui-inventory.md), which was extracted from PN's `pn.rc` and options pages. That includes:
- Real **MDI** with child windows you can tile and cascade, a Window menu, and horizontal/vertical split views.
- **Docking panes**: Projects, Output, Find Results, Tags, Text Clips, Scripts, File Browser, Open Files.
- PN's **menus, context menus, toolbars and keyboard shortcuts**, with a customizable toolbar and keyboard mapping.
- PN's **options tree** (General, Editor, Styles, Files, Tools, Text Clips, Extensions) with the same pages and settings.
- **Editing**: line operations (duplicate, transpose, move up/down), selection tools (join/split lines, strip trailing blanks, compress whitespace), line/stream/block comments, tabs↔spaces, multiple carets, virtual space, bookmarks, folding, Jump To, Command Mode.
- **Files**: encodings (ANSI, UTF-8 with or without BOM, UTF-16 LE/BE), line-ending conversion, RTF/HTML export, printing with headers and footers, write protection, backups on save.
- **Projects and workspaces** (`.pnproj` compatible) with magic folders, SmartStart templates for new files, and alternate-file pairs (`.c` ↔ `.h`).
- **Tools and clips**: per-scheme external tools with an output pane, text clips and code templates, ctags-based tags, autocomplete, script recording.

### New
| Feature | Summary |
|---|---|
| **TOML schemes** | One file per language (lexer, extensions, keywords, folding, comments). Theme files (`light`, `night`) map semantic roles to colours. Changes reload on save. 54 built-in languages: everything PN 2.4 shipped (Ruby, PHP, Pascal/Delphi, Fortran, Ada, D, assembler, LaTeX, Tcl, Lisp/Scheme, Matlab/Octave, Modula-2, NSIS, PL/SQL, Verilog, VHDL, Specman, IDL, DocBook, build output, ...), plus Go, BASIC (FreeBASIC/QBasic), Inno Setup, Rust, TOML, YAML, JSON, Markdown, Apache Velocity templates and log files (both with lexers of PN-Qt's own, since Lexilla has none). |
| **PN scheme importer** | `pnqt --import-scheme old.scheme [--output-dir DIR] [--force]` converts PN 2.4's XML schemes into TOML: keyword classes (including `master.scheme`), base languages, properties, folding and comment settings, extensions from `extmap.dat`. PN's style classes become theme roles. It runs without a display and explains anything it could not map. |
| **Night mode** | Dark editor theme plus a dark Qt palette for the window chrome. Follows the OS setting or a manual toggle. |
| **Preferences quick search** | A search box above the options tree filters pages, highlights matching controls and understands synonyms (`dark` → night mode, `eol` → line endings). It also finds keyboard shortcuts (`Ctrl+D`) and style names. Options apply immediately, and Cancel puts everything back. |
| **Keyboard mapping and style editor** | *Tools → Options → Keyboard* assigns any number of shortcuts to every command and says which command already uses a key. *Fonts and Colours → Styles* edits a theme's font and, per style, its colours and bold/italic/underline; your changes are saved as your own copy of the theme. |
| **Replace in Files** | Fourth tab of the Find dialog (Ctrl+Shift+R). Preview in Find Results, where you tick individual matches before replacing. Supports regex groups and case-preserving replace. Keeps each file's encoding and line endings, can write backups, undoes a whole batch in one step, and runs in a background thread. |
| **File diff** | *Tools → Compare Files…* (Ctrl+Alt+D) opens a **Diff Result** MDI window: side-by-side or inline, synced scrolling, highlighting of changed lines and characters, F8/Shift+F8 to move between changes, copy changes left or right, ignore-whitespace/case options, and `.patch` export. You can compare two files, two windows, a buffer against its saved file, or a buffer against the clipboard. |
| **Session restore** | Quitting never asks about unsaved changes: windows, layout, every document's state (selections, folds, bookmarks, split, minimap, zoom) and unsaved text come back on the next start. Autosave every 30 s doubles as crash recovery; files changed on disk since your edits get Compare / Keep Mine / Load Disk Version; missing files get a placeholder. Named sessions in *File → Sessions*, `--session NAME`, `--no-session`, `--new-session`. See [docs/session-restore.md](docs/session-restore.md). |
| **Arrange Naturally** | *Window → Arrange Naturally* sizes the windows by their content at the current zoom: as many as possible are shown completely, each only as big as it needs to be, and the rest share the remaining space so the most lines are visible. It tries both columns and rows and keeps whichever shows more. |
| **Window overlay** | *Window → Overlay on* lays one window transparently over another, with the same scrolling and zoom. Lines are aligned so changed lines stay on the same row: green lines exist only in your file, red only in the other, and changed lines blend to yellow. A toolbar has a transparency slider, swap, and next/previous difference (F7/Shift+F7). |
| **Follow Mode** | *View → Follow File* (Ctrl+Shift+F12) shows a growing log file live, like `tail -f`: new lines appear at the bottom, Pause holds them back and counts them, a separator marks where a file was rotated or cut short. A filter shows only the matching lines, highlight patterns colour lines (`error|exception`), and the **Log File** scheme colours times, levels, IPs, URLs and JSON. Changed lines light up and fade out after a reload, in followed files and after AI edits (*Options → Visual Help → Change Highlights*); a reload changes only the lines that differ, as one undo step. See [docs/follow-mode.md](docs/follow-mode.md). |
| **Encoding View** | *View → Byte View* shows the bytes of the file below the text, in the file's encoding with its byte order mark: offset, hex and characters, linked to the text's cursor and selection, coloured by kind (multi-byte, invalid, BOM, line ends, invisible characters). Bytes can be overwritten but never inserted or deleted. The status bar names the character at the cursor (Unicode name and bytes), *Options → Visual Help* can mark suspicious characters (no-break and zero-width spaces, look-alikes), *Tools → Fix Characters* cleans them up, and *File → Encoding → Reinterpret As* reads the same bytes in another encoding. Invalid UTF-8 bytes are kept, never silently replaced; files that are not text open as bytes, write protected. See [docs/hex-view.md](docs/hex-view.md). |
| **Transparent windows** | The window icon menu (top left of every document window) has a transparency slider: let the windows underneath shine through, or peek at them without moving anything. |
| **Minimap** | A narrow overview of the whole file on the right of each editor, with syntax colours and the visible part shaded. Click or drag to scroll. *View → Minimap* switches it for the active window; *Options → Defaults* sets it for new windows. |
| **Focus mode** | *View → Focus Mode* (Ctrl+Shift+F11): full screen without frame or bars. The panes and toolbars you had open float as small panels at about their usual places; Alt or the top edge brings back the menu, Esc or the ✕ in the top-right corner leaves and everything is exactly where it was. |
| **Show Me How** | *Help → Show Me How…* (Shift+F1): type what you want to do ("tile windows", "tab width"). The steps then light up on the real menus, toolbar buttons, options and panes, and the guide follows along as you click. |
| **Window background** | A gradient from the theme (default), your own gradient (straight or radial) or an image (fill, stretch, centre, tile, dimmed) behind the document windows, separately for light and night mode: *Options → Fonts and Colours → Window Background*. |
| **Single instance and command line** | Opening a file while PN-Qt runs sends it to the running window (as in PN; `--allowmulti` starts another). PN's switches work: `-l/--line`, `-c/--col`, `-s/--scheme`, `--readonly`, `--reset`; also `file:line:col`. A `portable` file next to the program keeps the settings beside it. |
| **Scripts without an interpreter** | Any program or script in the scripts folder is a filter: the selection goes to stdin and stdout replaces it (or goes to a new document or the Output pane). Recorded macros (*Tools → Record Script*) replay commands and typing. |
| **Help** | *Help → Contents*, or F1 on any menu item, dialog, option or pane, opens the help for it, in English or German. The same pages are published in the project wiki, and an AI assistant can read them through MCP. |
| **MCP server** | Off by default (*Options → MCP Server*). An AI assistant connects over localhost HTTP or `pnqt --mcp` (stdio). *Read only* lets it read documents (with unsaved changes), selections, search documents and files, diff, read bytes and character details, get the new lines of a followed file, and list commands, projects, settings and symbols. *Full control* also lets it edit (as undoable steps; patches are applied tolerantly), save, run commands and tools, Replace in Files, fix characters or reinterpret an encoding, follow files and highlight changes, change settings and project files. *Ask before each change* puts you in the loop. With **"show me how"** it can point at the real menu item, button, option or pane with numbered steps, or do the steps while you watch. See [`docs/mcp.md`](docs/mcp.md). |

## Architecture

```
src/
  app/        main window (QMainWindow + QMdiArea), menus, toolbars, docks
  editor/     EditorChild (QMdiSubWindow wrapping Scintilla), file encodings, commands
  schemes/    TOML schemes + themes, Lexilla binding, night mode, PN .scheme importer,
              lexers/ for languages Lexilla lacks (Velocity)
  features/   find/replace (+ in files), minimap, window overlay + LineDiff
  clips/      text clips and the Text Clips pane
  projects/   PN project files, project groups, the Projects pane
  tools/      user tools and the Output pane
  diff/       Myers diff engine (background thread), Diff Result window
  prefs/      settings registry (Options.cpp), Options dialog + quick search, keyboard and styles pages
  mcp/        MCP server + "show me how" guidance overlay
  settings/   INI/TOML settings files (no registry), keyboard map
data/
  schemes/    built-in language schemes (*.toml), compiled into the binary
  themes/     built-in themes: light.toml, night.toml
tests/        Qt Test unit tests (ctest)
third_party/  vendored Scintilla 5.6.9 (Qt port), Lexilla 5.5.5, toml++ 3.4.0
```

Main design decisions:
- **Qt 6 Widgets, C++17, CMake + Ninja.**
- **Scintilla and Lexilla are vendored** in `third_party/` (Scintilla's own Qt port), not taken from the distro's QScintilla.
- **One settings registry.** Each option is declared once (key, type, default, label, page, keywords). The registry builds the preference pages, the quick-search index, and the setting IDs the MCP server uses.
- **Stable IDs for every UI element and setting**, so the MCP guidance overlay can point at them.
- **Lazy startup.** Docks, dialogs, the diff window and the search index are created on first use. Schemes are compiled to a binary cache, and the MCP server starts after the first paint.
- **Settings are plain files** in the config directory, also on Windows (no Windows registry).

## Building

Requires Qt ≥ 6.4 (Widgets, Core5Compat; DBus on Linux), CMake ≥ 3.21, Ninja and a C++17 compiler. Scintilla, Lexilla and toml++ are vendored in `third_party/`.

```sh
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build          # unit tests
./build/pnqt [files...]
./build/pnqt --startup-time     # prints time to first paint and quits
```

On Ubuntu 24.04 (or a distrobox/container based on it):

```sh
sudo apt install build-essential cmake ninja-build git qt6-base-dev qt6-tools-dev qt6-5compat-dev libgl1-mesa-dev
```

Windows builds will use MSVC or MinGW. You can also cross-compile from Linux with MinGW + Qt.

## Roadmap

1. ✅ **Skeleton.** CMake, main window, MDI, open/save, Scintilla + Lexilla, TOML schemes, night mode.
2. ✅ **PN menus.** Menus, toolbars and shortcuts; find/replace; recent files; Window menu.
3. ✅ **Docks and diff.** Output + user tools, Find in Files, Replace in Files, Text Clips, Projects; Diff Result window; minimap; window overlay (visual diff of two MDI windows). File Browser, Open Files, Tags (universal-ctags; Jump To, Go to Definition) and Scripts panes (stdin/stdout filter scripts, recorded macros); project templates (PN .pnpt). Still open: markers in the minimap.
4. ✅ **Options.** Settings registry, Options dialog in PN's layout with quick search, keyboard mapping, theme style editor, PN `.scheme` importer, 53 schemes (PN's full set plus Go, BASIC, Inno Setup, Velocity), transparency slider for any window. Still open: PN's File Types, Alternate Files and SmartStart pages; editing keywords per scheme; style presets.
5. ✅ **MCP server.** Documents, editing, search/replace, diff, commands, projects, settings; read only or full control.
6. ✅ **Show me how.** The guidance overlay that points at real menus, buttons and options.
7. Packaging: AppImage/.deb for Linux, installer/zip for Windows.

### Platform decisions
- **Wayland and X11** are both supported from the start (tested mainly on X11, Wayland checked before each release).
- **No embedded Python.** PN's PyPN scripting is replaced by a simple script hook (selection or document in on stdin, result out on stdout), replayable macros, and the MCP server.
- **Same options on every platform**, with native backends: file associations use the registry on Windows and `.desktop`/MIME entries on Linux. Options that exist on only one platform are shown disabled elsewhere.

## Documentation

- [`docs/pn-qt-spec.md`](docs/pn-qt-spec.md): full design spec.
- [`CLAUDE.md`](CLAUDE.md): decisions, environment and working notes for AI-assisted development.
- [`docs/follow-mode.md`](docs/follow-mode.md), [`docs/hex-view.md`](docs/hex-view.md), [`docs/session-restore.md`](docs/session-restore.md): designs of Follow Mode, the Encoding View and session restore.
- [`docs/pn-ui-inventory.md`](docs/pn-ui-inventory.md): parity checklist covering every PN 2.4 menu, context menu, dialog and option.

For reference, menus and dialogs of the original PN are in `pnwtl/pn.rc` of [simonsteele/pn](https://github.com/simonsteele/pn).

## License

BSD, like the original Programmer's Notepad. PN-Qt is an independent rewrite and is not affiliated with the original author.
