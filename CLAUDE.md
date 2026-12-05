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
- **Window overlay** (new, visual diff, part of the M3 diffing work): Window → Overlay on lays this window transparently over another one, same geometry/zoom/scrolling; LineDiff aligns the rows with spacer annotations so changed lines stay on the same row; green = only in your (primary) file, red = only in the other, changed rows blend to yellow/orange. Overlay toolbar: transparency slider, swap, previous/next difference (F7 / Shift+F7), diff colours on/off, stop (moves the windows apart). Selections are hidden during the overlay and restored afterwards. Code: `src/features/OverlaySession`, `src/features/LineDiff`.
- **Minimap** (new): right-edge overview per editor, a second read-only Scintilla view sharing the document at minimum zoom; shaded viewport, click/drag to scroll. View → Minimap per window (like Line Numbers), the option is the default for new windows; off by default.
- **Follow Mode** (new, `docs/follow-mode.md`): changed lines light up and fade (`src/editor/Fade`, Options > Visual Help > Change Highlights; reloads, followed files and AI edits); a reload changes only the lines that differ (one undo step); View > Follow File = live `tail -f` view (read-only, rotation/truncation separators, `src/features/Follow`), Log File scheme with our own lexer (`src/schemes/lexers/LexLog.cpp`), filter and highlight patterns in the follow bar; MCP `follow_file`, `get_new_lines`, `highlight_changes`.
- **Encoding View** (new, `docs/hex-view.md`): View > Byte View below the text, linked caret/selection, the bytes in the file's encoding with the BOM (`src/editor/ByteView`, `Bytes::Map`); overwrite only, never insert/delete bytes; character info (status bar, Unicode names from `data/unicode/names.z`, `src/editor/CharInfo`), Options > Visual Help > Mark characters; Tools > Fix Characters and File > Encoding > Reinterpret As (`src/features/EncodingFixes`); files that are not text open as bytes, write protected; invalid UTF-8 bytes are kept, never silently replaced. MCP `read_bytes`, `char_info`, `find_suspicious_characters`, `show_bytes`, `fix_characters`, `reinterpret_encoding`.
- **MCP server built in**: documents, editing, find/replace in files, commands/tools, projects, settings, plus a "show me how" overlay that highlights real UI elements with numbered steps. Off by default. stdio + localhost HTTP.
- **Startup < 1 s** (target < 400 ms): lazy docks/dialogs, scheme cache, MCP after first paint.
- **Settings**: files in the config dir (no registry).
- **License**: BSD-3-Clause, like PN (`LICENSE`).
- **Wayland + X11**: both from day one, main testing on X11. Nothing may *require* X11 (no global window positioning); small optional X11 hints behind a runtime platform check are fine (e.g. `src/app/WindowFrame.cpp` sets `_GTK_THEME_VARIANT` for dark title bars, no-op on Wayland); the guidance overlay draws only inside our own windows; floating-dock geometry restore is best effort on Wayland. Check Wayland before each release.
- **Scripting**: no embedded Python (PyPN dropped). Script hook instead: a user script gets the selection/document on stdin and its stdout replaces it; scripts appear in the Scripts pane and Tools menu. Record Script records command IDs as a replayable macro. Anything bigger goes through MCP. Embedded Lua/QJSEngine possibly later.
- **Platform-specific options**: same option pages everywhere, native backend per platform. File associations: registry on Windows; `.desktop` file + MIME entries in `~/.local/share` + `xdg-mime default` on Linux. Semi-transparent Find dialog via `setWindowOpacity` on all platforms. Options that truly exist on one platform only stay visible but disabled elsewhere, with a tooltip saying why.

## Environment
- Developer runs Linux Mint 22; all dev tools live in a distrobox `pnqt` (ubuntu:24.04). Do not suggest installing dev tools on the host.
- Packages in the box: build-essential cmake ninja-build git qt6-base-dev qt6-tools-dev qt6-l10n-tools qt6-5compat-dev libgl1-mesa-dev universal-ctags librsvg2-bin (lupdate/lrelease/linguist come with qt6-l10n-tools; rsvg-convert renders the app icon; Qt 6.4.2; Core5Compat is needed by Scintilla's Qt port; ctags is a runtime tool for Tags, tests skip without it). Passwordless sudo works inside the box.
- Build: `cmake -B build -G Ninja && cmake --build build && ./build/pnqt`
- Tests: `ctest --test-dir build` (Qt Test, offscreen). `./build/pnqt --startup-time` prints ms to first paint and quits (M1: ~150 ms).
- `PNQT_CONFIG_DIR=<dir>` overrides the config dir (used by tests; handy for clean runs). Every test includes `tests/testconfig.h`, which sets a temporary config dir when the binary is run directly, so tests never touch the real settings.
- Qt 6.4 lacks `QStyleHints::colorScheme()` (6.5+): night mode reads the freedesktop portal over D-Bus on Linux; code has `QT_VERSION` branches for both.

## Code layout and conventions
- `src/{app,editor,schemes,settings}` → static lib `pnqt_core` (tests link it); `src/main.cpp` → `pnqt`.
- `data/schemes/*.toml`, `data/themes/*.toml` are compiled in as `:/schemes`, `:/themes`; files in `<config>/schemes|themes` override by name and hot-reload.
- Scheme TOML: `[scheme]` (name, title, lexer, extensions, filenames), `[comments]`, `[keywords]` (`0 = "..."`), `[properties]`, `[styles]` (`style number = "role"`), optional `[colours.light]` / `[colours.night]` (`style number = { fg, bg, bold, ... }`: the language's own colours over the role, edited on Fonts and Colours > Advanced). Everything after a `[table]` header belongs to it, so top-level keys are not used.
- Styling: each Lexilla style gets a semantic role (explicit `[styles]` entry, else derived from the lexer's style tags); themes map roles to colours with fallback `a.b.c → a.b → a → default`.
- **Options** are declared once in `src/prefs/Options.cpp` (`Prefs::Registry`); read them with `Prefs::flag/number/text("id")` and react to `Registry::changed(id)`. A new option = one declaration (+ wiring); the Preferences dialog page and the search come from it. Pages that are not option lists are registered with `PreferencesDialog::setCustomPage` (Keyboard, Styles, Tools, ...).
- `tests/tst_schemes` checks every built-in scheme against Lexilla (lexer names, keyword sets, property names, roles present in both themes). Run it after editing schemes.
- Vendored code in `third_party/` is unmodified; build glue is in `third_party/CMakeLists.txt`.
- Commands are QActions with stable string ids as objectName (`edit.line.duplicate`); keyboard mapping, macros and MCP address them by id. Register them through `MainWindow::cmd/docCmd/sciCmd/later`.
- **Help** (`src/help`, `docs/help/<lang>/{menus,dialogs,panes,options,guides}/*.md`, compiled in as `:/help`): entries are `<!-- id: <command/option/control id> -->` before a `###` heading, pages carry `<!-- ui: <menu/dialog/pane/prefs.page id> -->`; F1 and the Help/? buttons find them through object names, so give new menus, dialogs, panes and controls stable object names and a help entry (at most ~3 sentences; longer things go into a guide). Every language has the same pages and entries (`tst_help`). The wiki is generated from the same files by a GitHub Action.
- **Translations** (`translations/`, how to: `translations/README.md`): every interface text goes through `tr()` (or `QCoreApplication::translate`); `cmake --build build --target update_translations` refreshes `translations/pnqt_de.ts`, the user translates it in Qt Linguist, the build compiles it to `:/i18n/pnqt_de.qm`, `src/app/Translation` loads it at startup (Options > Interface > Language, needs a restart). `tst_i18n` fails on any visible text that is not translatable; `tst_mnemonics_en`/`_de` on two items of a menu/dialog/options page with the same Alt letter. New texts: add a German draft (unfinished) to the .ts. A file's free `tr()` helper only works in free functions, not in member functions of classes without Q_OBJECT.
- **Tooltip rule (UI):** every icon, toolbar button and toolbar widget has a tooltip ("hover overlay") naming its function, plus its keyboard shortcut if it has one. Anything greyed out says in its tooltip *why* it is disabled (and ideally how to enable it). Commands get this centrally: `MainWindow::updateToolTip` builds the text from the action text/`pnqtDescription` + shortcut, `setCommandEnabled(id, on, reason)` / `later(...)` store the reason. In menus, where the shortcut is already visible, only disabled items show a tooltip (the reason). `tst_mainwindow` checks every toolbar item; `tst_help disabledHaveReasons` checks that every greyed-out command has a stored reason and every greyed-out control in the dialogs, panes and options pages has a hover text.

## Milestones
1. CMake skeleton, main window, MDI, open/save, Scintilla + Lexilla, TOML schemes, night mode.  ✅ done
2. PN menus/toolbars/shortcuts, find/replace, recent files, Window menu.  ✅ done
3. Docks: output + tools, find in files, replace in files, text clips, projects; Diff Result window; minimap; window overlay.  ✅ done (open: minimap markers)
4. Settings registry, preferences dialog with quick search, keyboard mapping, PN .scheme importer.  ✅ done (open: PN's File Types / Alternate Files / SmartStart pages, per-scheme keyword editing, style presets)
5. MCP server: documents, editing, search/replace, diff, commands, projects, settings.  ✅ done (`src/mcp`, `docs/mcp.md`): Read only / Full control, ask-before-changes
6. Guidance overlay ("show me how").  ✅ done (`src/guidance`, Help > Show Me How..., MCP highlight_ui/show_steps)
7. Packaging: AppImage/.deb, Windows installer/zip (MinGW cross-compile).

## Working style
- Small, buildable steps; build and run after each change.
- Check new features against `docs/pn-ui-inventory.md` so nothing from PN is dropped.
