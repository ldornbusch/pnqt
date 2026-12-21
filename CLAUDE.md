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
- **Schemes**: TOML, one file per language + theme files (light/night) mapping semantic roles to colors. Importer for old PN `.scheme` XML.
- **Preferences**: PN tree layout + quick-search box (filters tree, highlights controls, synonyms, searches shortcuts and schemes). All options declared once in a settings registry that drives pages, search and MCP.
- **MCP server built in**: documents, editing, find/replace in files, commands/tools, projects, settings, plus a "show me how" overlay that highlights real UI elements with numbered steps. Off by default. stdio + localhost HTTP.
- **Startup < 1 s** (target < 400 ms): lazy docks/dialogs, MCP after first paint.
- **Settings**: files in the config dir (no registry).
- **Wayland + X11**: both from day one, main testing on X11. Nothing may *require* X11 (no global window positioning); small optional X11 hints behind a runtime platform check are fine (e.g. `src/app/WindowFrame.cpp` sets `_GTK_THEME_VARIANT` for dark title bars, no-op on Wayland); the guidance overlay draws only inside our own windows; floating-dock geometry restore is best effort on Wayland. Check Wayland before each release.
- **Scripting**: no embedded Python (PyPN dropped). Script hook instead: a user script gets the selection/document on stdin and its stdout replaces it; scripts appear in the Scripts pane and Tools menu. Record Script records command IDs as a replayable macro. Anything bigger goes through MCP. Embedded Lua/QJSEngine possibly later.
- **Platform-specific options**: same option pages everywhere, native backend per platform. File associations: registry on Windows; `.desktop` file + MIME entries in `~/.local/share` + `xdg-mime default` on Linux. Semi-transparent Find dialog via `setWindowOpacity` on all platforms. Options that truly exist on one platform only stay visible but disabled elsewhere, with a tooltip saying why.
- **One tool, not many** (design boundary): PN-Qt stays a text editor. A feature belongs only if it is about the text in front of you; anything that would make sense as its own program (debugger, terminal, Git client, AI chat panel, full hex editor, remote file browser) stays outside or is called as an external tool. No open plugin API. Compiling, building, linting, formatting, running tests etc. go through the **Tools** system (per-scheme tools, Output pane, error-line parsing with click-to-jump), never as built-in build systems. **No debugging in the editor**: that is where an editor turns into an IDE. AI help inside the editor only as Tools (e.g. `claude -p` on the selection) or through MCP, never as a chat pane.
- **No file renaming on disk** (one-tool rule, PN issue #141): Save As covers it, and projects under version control make on-disk renames complex. Renaming the project, virtual folders and display names in the Projects pane is fine.
- **No pilcrow line-end marker** (PN issue #197): the line-end markers already tell CR, LF and CRLF apart.
- **Font ligatures**: work through Qt's text shaping; no on/off switch on purpose (users pick a font without ligatures, e.g. Fira Mono, JetBrains Mono NL, Cascadia Mono).

## Environment
- Developer runs Linux Mint 22; all dev tools live in a distrobox `pnqt` (ubuntu:24.04). Do not suggest installing dev tools on the host.
- Packages in the box: build-essential cmake ninja-build git qt6-base-dev qt6-tools-dev qt6-l10n-tools qt6-5compat-dev libgl1-mesa-dev universal-ctags librsvg2-bin (lupdate/lrelease/linguist come with qt6-l10n-tools; rsvg-convert renders the app icon; Qt 6.4.2; Core5Compat is needed by Scintilla's Qt port; ctags is a runtime tool for Tags, tests skip without it). Passwordless sudo works inside the box.
- Build: `cmake -B build -G Ninja && cmake --build build && ./build/pnqt`
- Tests: `ctest --test-dir build` (Qt Test, offscreen). `./build/pnqt --startup-time` prints ms to first paint and quits (M1: ~150 ms).
- `PNQT_CONFIG_DIR=<dir>` overrides the config dir (used by tests; handy for clean runs). Every test includes `tests/testconfig.h`, which sets a temporary config dir when the binary is run directly, so tests never touch the real settings.
- Qt 6.4 lacks `QStyleHints::colorScheme()` (6.5+): night mode reads the freedesktop portal over D-Bus on Linux; code has `QT_VERSION` branches for both.

## Code layout and conventions
- Every folder under `src/` (`app`, `editor`, `schemes`, `settings`, `prefs`, `features`, `diff`, `tools`, `clips`, `projects`, `session`, `mcp`, `guidance`, `help`) → static lib `pnqt_core` (tests link it); `src/main.cpp` → `pnqt`.
- `data/schemes/*.toml`, `data/themes/*.toml` are compiled in as `:/schemes`, `:/themes`; files in `<config>/schemes|themes` override by name and hot-reload.
- Scheme TOML: `[scheme]` (name, title, lexer, extensions, filenames), `[comments]`, `[keywords]` (`0 = "..."`), `[properties]`, `[styles]` (`style number = "role"`), optional `[colors.light]` / `[colors.night]` (`style number = { fg, bg, bold, ... }`: the language's own colors over the role, edited on Fonts and Colors > Advanced). Everything after a `[table]` header belongs to it, so top-level keys are not used.
- Styling: each Lexilla style gets a semantic role (explicit `[styles]` entry, else derived from the lexer's style tags); themes map roles to colors with fallback `a.b.c → a.b → a → default`.
- **Options** are declared once in `src/prefs/Options.cpp` (`Prefs::Registry`); read them with `Prefs::flag/number/text("id")` and react to `Registry::changed(id)`. A new option = one declaration (+ wiring); the Preferences dialog page and the search come from it. Pages that are not option lists are registered with `PreferencesDialog::setCustomPage` (Keyboard, Styles, Tools, ...).
- `tests/tst_schemes` checks every built-in scheme against Lexilla (lexer names, keyword sets, property names, roles present in both themes). Run it after editing schemes.
- Vendored code in `third_party/` is unmodified; build glue is in `third_party/CMakeLists.txt`.
- Commands are QActions with stable string ids as objectName (`edit.line.duplicate`); keyboard mapping, macros and MCP address them by id. Register them through `MainWindow::cmd/docCmd/sciCmd`.
- **Help** (`src/help`, `docs/help/<lang>/{menus,dialogs,panes,options,guides}/*.md`, compiled in as `:/help`): entries are `<!-- id: <command/option/control id> -->` before a `###` heading, pages carry `<!-- ui: <menu/dialog/pane/prefs.page id> -->`; F1 and the Help/? buttons find them through object names, so give new menus, dialogs, panes and controls stable object names and a help entry (at most ~3 sentences; longer things go into a guide). Every language has the same pages and entries (`tst_help`). The wiki is generated from the same files by a GitHub Action.
- **Translations** (`translations/`, how to: `translations/README.md`): every interface text goes through `tr()` (or `QCoreApplication::translate`); `cmake --build build --target update_translations` refreshes `translations/pnqt_de.ts`, the user translates it in Qt Linguist, the build compiles it to `:/i18n/pnqt_de.qm`, `src/app/Translation` loads it at startup (Options > Interface > Language, needs a restart). `tst_i18n` fails on any visible text that is not translatable; `tst_mnemonics_en`/`_de` on two items of a menu/dialog/options page with the same Alt letter. New texts: add a German draft (unfinished) to the .ts. A file's free `tr()` helper only works in free functions, not in member functions of classes without Q_OBJECT. All German texts were reviewed by the user on 9 Dec 2026 (marked finished).
- **Spelling**: American English everywhere (texts, help, code names, settings keys, TOML keys such as `[colors.light]`). Only Scintilla/Lexilla's own names (`SCI_SETELEMENTCOLOUR`, `ColourTo`) and other projects' license texts keep British spelling; "colour" stays as an extra word for the Options search.
- **Tooltip rule (UI):** every icon, toolbar button and toolbar widget has a tooltip ("hover overlay") naming its function, plus its keyboard shortcut if it has one. Anything grayed out says in its tooltip *why* it is disabled (and ideally how to enable it). Commands get this centrally: `MainWindow::updateToolTip` builds the text from the action text/`pnqtDescription` + shortcut, `setCommandEnabled(id, on, reason)` stores the reason. In menus, where the shortcut is already visible, only disabled items show a tooltip (the reason). `tst_mainwindow` checks every toolbar item; `tst_help disabledHaveReasons` checks that every grayed-out command has a stored reason and every grayed-out control in the dialogs, panes and options pages has a hover text.

## Release and packaging
- **0.1.0 published on 12 Dec 2026** (tag `v0.1.0`). Further releases are not planned for now; the project continues with small fixes.
- `.github/workflows/build.yml` builds the AppImage, the .deb, the .rpm (Fedora), the Arch package (`packaging/arch/PKGBUILD`), the Windows zip and the Windows installer (Inno Setup, `packaging/windows/pnqt.iss`; MSVC on the runner), tries each package once, adds build attestations (`gh attestation verify <file> --repo ldornbusch/pnqt`), and on a tag `v<version>` puts them with checksums into a draft release. Actions are pinned to commits, downloaded tools to checksums, Chocolatey packages to versions, the Fedora/Arch images to digests. The workflow runs when started by hand, for pull requests and for a version tag, not on every push.
- The license notices (`THIRD-PARTY-NOTICES.txt`, `licenses/`) must be in every package.
- Release steps (test the packages, tag, VirusTotal scan of the Windows files, publish the draft by hand): `docs/development.md`, "Making a release".

## Tasks
- **What to do next:** `docs/todo.md` (next tasks first, then open items and larger plans with their specs).
- **What is built:** `docs/done.md` (milestones and finished tasks, with where the code is).
- **Open items from the original PN issue list**, with status, effort and rationale: `docs/pn-issues-review.md`.
- When a task is finished, move it from `docs/todo.md` to `docs/done.md` (one or two lines: what, where in the code, date). Decisions that stay true go into "Decisions already made" above, not into the todo list.

## Working style
- Small, buildable steps; build and run after each change.
- Check new features against `docs/pn-ui-inventory.md` so nothing from PN is dropped.
