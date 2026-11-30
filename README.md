# PN-Qt

**A cross-platform rewrite of [Programmer's Notepad](https://github.com/simonsteele/pn) for Linux and Windows.**

Programmer's Notepad 2.4 is a fast Windows-only editor built on Win32/WTL. It has not been developed since 2017. PN-Qt keeps PN's UI and feature set: the same menus, toolbars, shortcuts, docking panes and options tree. Under the hood it uses Qt 6 and current Scintilla/Lexilla, and it adds a few features PN never had.

> **Status:** early development. Milestones 1 and 2 are done: an MDI editor with Scintilla/Lexilla, 24 TOML language schemes, light/night themes, encoding-preserving open/save, and PN's menus, toolbar, shortcuts, Find/Replace dialog, quick find, recent files and Window menu. The spec is in [`docs/pn-qt-spec.md`](docs/pn-qt-spec.md); see the [Roadmap](#roadmap).

| Light mode | Night mode |
|---|---|
| ![PN-Qt in light mode: MainWindow.cpp and CMakeLists.txt tiled, with an ancient legend floating above them](docs/images/screenshot-light.png) | ![PN-Qt in night mode: the same windows with dark editor and window chrome](docs/images/screenshot-night.png) |

*PN-Qt editing its own source: C++ and CMake tiled in the back, an ancient legend floating above them, because real MDI windows can overlap. Night mode switches the editor colours and the window chrome.*

---

## Why

- **PN users moving to Linux** should find every menu item, dialog and option where they expect it.
- **Modern highlighting**: Lexilla lexers cover many more languages, and colours come from shared theme files, so every language supports night mode.
- **Works with AI tools**: a built-in MCP server lets an AI assistant read and edit documents, run project-wide find/replace, show its changes in a diff window, and point at real UI elements to show you how to do something.
- **Fast**: cold start under 1 s, with a target of under 400 ms.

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
| **TOML schemes** | One file per language (lexer, extensions, keywords, folding, comments). Theme files (`light`, `night`) map semantic roles to colours. Changes reload on save. `pnqt --import-scheme old.scheme` converts PN's XML schemes. |
| **Night mode** | Dark editor theme plus a dark Qt palette for the window chrome. Follows the OS setting or a manual toggle. |
| **Preferences quick search** | A search box above the options tree filters pages, highlights matching controls and understands synonyms (`dark` → night mode, `eol` → line endings). It also finds keyboard shortcuts (`Ctrl+D`) and scheme names. |
| **Replace in Files** | Fourth tab of the Find dialog (Ctrl+Shift+R). Preview in Find Results, where you tick individual matches before replacing. Supports regex groups and case-preserving replace. Keeps each file's encoding and line endings, can write backups, undoes a whole batch in one step, and runs in a background thread. |
| **File diff** | *Tools → Compare Files…* (Ctrl+Alt+D) opens a **Diff Result** MDI window: side-by-side or inline, synced scrolling, highlighting of changed lines and characters, F8/Shift+F8 to move between changes, copy changes left or right, ignore-whitespace/case options, and `.patch` export. You can compare two files, two windows, a buffer against its saved file, or a buffer against the clipboard. |
| **Minimap** | A narrow overview of the whole file on the right of each editor, with syntax colours and the visible part shaded. Click or drag to scroll. *View → Minimap.* |
| **MCP server** | Off by default. Runs over stdio or localhost HTTP. Tools cover documents, editing (including applying a unified diff), find/replace in files, diff, menu commands and PN tools, projects, settings, and a **"show me how" overlay** that highlights real UI elements with numbered steps. Every edit can be undone, and you can require confirmation before anything is written. |

## Architecture

```
src/
  app/        main window (QMainWindow + QMdiArea), menus, toolbars, docks
  editor/     EditorChild (QMdiSubWindow wrapping Scintilla), file encodings, commands
  schemes/    TOML schemes + themes, Lexilla binding, night mode, PN .scheme importer
  features/   find/replace (+ in files), projects, text clips, tools + output, tags, autocomplete
  diff/       Myers diff engine (background thread), Diff Result window
  prefs/      settings registry, preferences dialog, quick search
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
3. Docks: output + tools, find in files, replace in files, text clips, projects; Diff Result window; minimap; window overlay (visual diff of two MDI windows). Done so far: window overlay, Find in Files, Replace in Files, Diff Result window. ← *in progress*
4. Settings registry, preferences dialog with quick search, keyboard mapping, PN `.scheme` importer.
5. MCP server: documents, editing, search/replace, diff, commands, projects, settings.
6. Guidance overlay ("show me how").
7. Packaging: AppImage/.deb for Linux, installer/zip for Windows.

### Platform decisions
- **Wayland and X11** are both supported from the start (tested mainly on X11, Wayland checked before each release).
- **No embedded Python.** PN's PyPN scripting is replaced by a simple script hook (selection or document in on stdin, result out on stdout), replayable macros, and the MCP server.
- **Same options on every platform**, with native backends: file associations use the registry on Windows and `.desktop`/MIME entries on Linux. Options that exist on only one platform are shown disabled elsewhere.

## Documentation

- [`docs/pn-qt-spec.md`](docs/pn-qt-spec.md): full design spec.
- [`CLAUDE.md`](CLAUDE.md): decisions, environment and working notes for AI-assisted development.
- [`docs/pn-ui-inventory.md`](docs/pn-ui-inventory.md): parity checklist covering every PN 2.4 menu, context menu, dialog and option.

For reference, menus and dialogs of the original PN are in `pnwtl/pn.rc` of [simonsteele/pn](https://github.com/simonsteele/pn).

## License

BSD, like the original Programmer's Notepad. PN-Qt is an independent rewrite and is not affiliated with the original author.
