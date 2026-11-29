# PN-Qt — Programmer's Notepad rewrite for Linux + Windows

## What this is
A cross-platform rewrite of Programmer's Notepad 2.4 (https://github.com/simonsteele/pn, BSD, Win32/WTL, inactive since 2017).
Keep PN's exact UI and feature set; modernise highlighting; add a few features.
Full spec: `docs/pn-qt-spec.md`. Parity checklist (every menu, dialog, option of PN): `docs/pn-ui-inventory.md`.
The original source can be cloned for reference: `git clone --depth 1 https://github.com/simonsteele/pn /tmp/pn` (menus/dialogs are in `pnwtl/pn.rc`).

## Decisions already made
- **Toolkit**: Qt 6 Widgets, C++17, CMake + Ninja.
- **Editor component**: current Scintilla + Lexilla, vendored in `third_party/` (Scintilla's Qt port), not the distro QScintilla.
- **UI**: real MDI (QMdiArea: tile, cascade, Window menu), PN docking panes, PN menus/toolbars/shortcuts, PN options tree.
- **Schemes**: TOML, one file per language + theme files (light/night) mapping semantic roles to colours. Importer for old PN `.scheme` XML.
- **Night mode**: dark editor theme + dark Qt palette; follow OS or manual toggle.
- **Preferences**: PN tree layout + quick-search box (filters tree, highlights controls, synonyms, searches shortcuts and schemes). All options declared once in a settings registry that drives pages, search and MCP.
- **Replace in Files**: new (PN only has Find in Files). Fourth tab in the Find dialog, preview in Find Results with per-match ticks, keeps encoding/line endings, backups, undo of the whole batch, background thread.
- **Diff** (files only, mainly so the AI can show its changes): compare two files (or open windows, file vs saved, vs clipboard) in a Diff Result MDI window: side-by-side with synced scrolling, changed lines + inline changes highlighted, next/prev change, copy change left/right, ignore whitespace/case, export unified diff. Also from Find Results/Projects context menus and via MCP.
- **MCP server built in**: documents, editing, find/replace in files, commands/tools, projects, settings, plus a "show me how" overlay that highlights real UI elements with numbered steps. Off by default. stdio + localhost HTTP.
- **Startup < 1 s** (target < 400 ms): lazy docks/dialogs, scheme cache, MCP after first paint.
- **Settings**: files in the config dir (no registry).
- **License**: BSD, like PN.

## Environment
- Developer runs Linux Mint 22; all dev tools live in a distrobox `pnqt` (ubuntu:24.04). Do not suggest installing dev tools on the host.
- Packages in the box: build-essential cmake ninja-build git qt6-base-dev qt6-tools-dev libgl1-mesa-dev.
- Build: `cmake -B build -G Ninja && cmake --build build && ./build/pnqt`

## Milestones
1. CMake skeleton, main window, MDI, open/save, Scintilla + Lexilla, TOML schemes, night mode.  ← start here
2. PN menus/toolbars/shortcuts, find/replace, recent files, Window menu.
3. Docks: output + tools, find in files, replace in files, text clips, projects; Diff Result window.
4. Settings registry, preferences dialog with quick search, keyboard mapping, PN .scheme importer.
5. MCP server: documents, editing, search/replace, commands, projects, settings.
6. Guidance overlay ("show me how").
7. Packaging: AppImage/.deb, Windows installer/zip (MinGW cross-compile).

## Open questions (ask the user when relevant)
- Wayland and X11 both, or X11 first?
- Keep PN's Python scripting (PyPN), or rely on MCP + a simple script hook?
- Windows-only options (file associations, translucent find dialog): Linux equivalents via .desktop MIME?

## Working style
- Small, buildable steps; build and run after each change.
- Check new features against `docs/pn-ui-inventory.md` so nothing from PN is dropped.
