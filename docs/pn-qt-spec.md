# PN-Qt — Design Spec (draft 5)

A cross-platform rewrite of Programmer's Notepad (simonsteele/pn) that keeps PN's exact UI and feature set, built on Qt 6 + current Scintilla/Lexilla. Full parity checklist: `docs/pn-ui-inventory.md`.

## Goals
- **Same UI as PN 2.4**: MDI child windows (tile/cascade/Window menu, plus *Arrange Naturally*: windows sized by their content, as many as possible complete, the rest sharing the space; columns and rows tried, the better kept; `src/app/WindowArranger`), docking panes (Projects, Output, Find Results, Tags, Text Clips, Scripts, File Browser, Open Files), same menus, context menus, toolbars, shortcuts and options-dialog tree.
- **One codebase**: native builds for Linux and Windows (CMake; MSVC or MinGW on Windows, GCC/Clang on Linux; cross-compile Windows from Linux via MinGW + Qt).
- **Modern highlighting**: Lexilla lexers; many more languages out of the box.
- **New scheme format**: TOML; importer for old PN `.scheme` XML.
- **Night mode**: dark editor themes + dark Qt palette/chrome + dark window title bars (X11 `_GTK_THEME_VARIANT`, Windows DWM dark mode); follows OS setting or manual toggle.
- **Preferences dialog with quick search** (see below).
- **Replace in Files** across directories (see below).
- **File diff** in a Diff Result window (see below).
- **Minimap** beside each editor (see below).
- **Built-in MCP server** (see below).
- **Startup < 1 s** (target cold start < 400 ms on a typical machine).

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

## Preferences dialog with quick search
- Same tree as PN (General, Editor, Styles, Files, Tools, Text Clips, Extensions) and the same pages, so PN users find things where they expect.
- **Search box at the top of the tree** (focused on open, Ctrl+F inside the dialog).
  - Filters the tree as you type: pages without matches are hidden, matching pages show a hit count.
  - On the open page, matching controls are highlighted and the first one is scrolled into view and focused.
  - Matches labels, tooltips, group names and extra keywords/synonyms (e.g. "dark" → night mode, "indent" → tabs/spaces, "eol" → line endings, "font" → all style pages).
  - Also searches **keyboard shortcuts** (by command name or key, e.g. "Ctrl+D") and **scheme names**, jumping straight to the right entry.
  - Up/Down moves between results, Enter jumps, Esc clears.
- Implemented through one **settings registry**: every option is declared once (key, type, default, label, page, keywords). Pages are built from it, the search index comes from it, and the MCP server uses the same IDs to read, change or point at a setting.
- Changes apply live where possible (themes, fonts, visual help), with Reset per page and Reset all.
- **Done in M4** (`src/prefs/`):
  - Tree as PN 2.4: General (Defaults, Editing, Visual Help, Confirmations, Interface, Keyboard, Autocomplete), Fonts and Colours (Styles), Files (New Files), Integration, Tools, Extensions. Tools > Options opens it.
  - `Prefs::Registry` (`Options.cpp` declares every option: id, ini key, type, default, page, group, label, help, keywords, `enabledBy`, `unavailable`); values in `pnqt.ini` under the keys used before, so existing settings carry over (the General page is stored as `app/...`: a group called "general" does not survive a restart in Qt's INI format on Linux; old values are taken over by `Settings::migrate`). PN options that do not work yet are shown disabled with the reason as tooltip.
  - Everything applies at once; Cancel restores the values from when the dialog opened (including shortcuts and theme files); Reset Page / Reset All.
  - Search: all words must match (labels, help, groups, synonyms, choices, page titles); key-like words ("ctrl+d") match whole shortcuts; hits are bold in the link colour; the result line says "n of m". Custom pages add their own entries (every command with its shortcuts, every style role, Edit Tools).
  - Keyboard page (`Keymap`, `KeyboardPage`): commands by menu, current shortcuts (Remove, Reset Command), a key field (Add; a key another command uses is named and moved), Reset All Shortcuts. Changes are saved as overrides in `[keys]` (`none` = no shortcut).
  - Styles page (`StylesPage`): edits a theme (font, and per role text/background colour, bold/italic/underline, fill to end of line; unset values inherit). Saved as the user's copy `<config>/themes/<name>.toml`; Reset Style / Reset Theme.
  - Wired options: maximize new windows, full path in titles, blank document on start, remember open files and projects, backups (`.bak`), editing read-only files, MRU size, tabs; defaults for new windows (line numbers, wrap, EOL/whitespace markers, tabs, tab width, line endings, encoding); caret scroll limits, block caret, multiple selections/typing, virtual space; indentation guides, folding, selected-word highlight, current-line highlight, line padding, long-line edge; minimap; re-open/dropped-file confirmations; open dialog folder; Find dialog hide/transparency; autocomplete (on/off, keywords, after N characters, closing HTML/XML tags); night mode and the light/night themes; strip trailing blanks / final newline on save; default scheme for new files.
  - PN's scheme set (generated from PN's own keyword lists, then curated; styles mapped from the lexers' SCE_* names): Ruby, PHP (hypertext, .php moved out of html), Pascal/Delphi, Fortran (free and fixed form), Ada, D, assembler, LaTeX (takes .cls from vb), Lisp, Scheme/Racket, Matlab and Octave (no extension: .m stays Objective-C), Modula-2, NSIS, PL/SQL, Specman E, Tcl/Tk, Verilog/SystemVerilog, VHDL, IDL, DocBook, Output/Build Log (errorlist, .log), plus Inno Setup. 53 schemes in all.
  - View > Schemes and File > New list the schemes by letter: a letter with several schemes is a submenu (`&C` → C / C++, C#, CMake, CSS), a single one stays a direct entry; the current scheme's letter is ticked. The toolbar's scheme box stays a flat sorted list (typing a letter jumps there).
  - Focus mode (new): View > Focus Mode (Ctrl+Shift+F11). Frameless full screen; menu bar, status bar, toolbars and panes step aside. Visible docked panes and toolbars become panels inside the window at about their old positions (drag by the title, resize, ✕ hides; panes opened meanwhile become panels too). The menu bar comes back with Alt alone or at the top edge, a ✕ exit button fades in near the top-right corner, Esc leaves when nothing else needs it (autocomplete, extra carets, text boxes, popups). Leaving restores window state, geometry, docks and toolbars exactly (saveState). Panels stay inside our own window, so it behaves the same on Wayland.
  - Window background (new): Options > Fonts and Colours > Window Background, separately for light and night: gradient from the theme (default: palette Dark, lighter at the start, tinted toward Highlight at the end), plain theme colour, own gradient (two colours; vertical, horizontal, diagonal, radial) or an image (fill, stretch, centre, tile) dimmed toward the theme colour. Rendered once per size and settings (cache; decoded image kept), resizes debounced. Options gained colour and image pickers and value-dependent enabling (`enabledBy = "id=value|value"`).
  - Project templates (PN 2.4 `.pnpt`): built in ("Build Settings") plus `<config>/projects/*.pnpt`. New Project and project Properties choose the template (`typeId`); Properties shows one tab per template group with typed fields (option, int, text, optionlist, filePath, folderPath) for projects and for their files. Values are stored as PN does, in the template's namespace under the project/file element (PN's prefixed form is read and kept); unchanged defaults are not stored. Tools: `$(ProjectProp:group.category.name)`, `$(FileProp:group.category.name)`.
  - Single instance (PN default; Options > General "Allow multiple instances"): later starts hand their arguments and working directory to the running window over a local socket (per user and config dir) and quit; the window comes to the front (best effort on Wayland). Command line as in PN: `--allowmulti`, `--reset` (moves the config dir aside to `*.bak-<time>`), `--exit`, `-z X` (ignored, Windows Notepad replacement), per file `-l/--line N`, `-c/--col N`, `-s/--scheme NAME`, `--readonly`, plus `file:line[:col]`, `--help`, `--version`. Portable mode: a file `portable` next to the program keeps settings in `<program dir>/settings`.
  - Scripts (no embedded interpreter): files in `<config>/scripts`, subfolders are groups. Filter scripts get the selection (or the document) on stdin, stdout replaces it (one undo step, document line endings kept, a trailing newline the selection did not have is dropped, nothing changes on a non-zero exit; stderr goes to the Output pane). Header lines `pnqt-name:`, `pnqt-input: selection|document|none`, `pnqt-output: replace|insert|new|output|none`. Non-executable files run through an interpreter by extension (.py .sh .pl .rb .js .lua .php; .ps1 .bat on Windows). Scripts pane (Alt+F10: Run, Edit, New Script with a template, Open Scripts Folder, Refresh; watches the folder) and Tools > Scripts. Tools > Record Script / Stop Recording: command ids plus Scintilla's editing messages as a `.pnmacro` (JSON) in `scripts/Recorded`, replayed as one undo step; "● REC" in the status bar. Edit > Use As Script saves the document as a script (executable if it starts with `#!`).
  - Tags (universal-ctags, run in the background on a copy of the buffer, so unsaved edits count; JSON output): Tags pane (Alt+F9) with kind groups, members nested under class/struct/enum, filter box, Sort by Name / Expand All / Collapse All / Refresh; updates on activation, save and (option) while typing. Edit > Jump To (Alt+G): fuzzy list of the document's tags. Go to Definition (F12, editor context menu): the word at the caret in the active and the other open documents; one definition jumps, several show a menu (definitions before prototypes). Tag names feed autocomplete (Options > Autocomplete > Include Tags). Options > Tools > Tags: ctags program, update while typing. Without universal-ctags the commands are disabled with the reason (install hint).
  - Open Files pane (View > Windows > Open Files): document windows newest first, modified / read-only icons, full path tooltip, click switches, right-click shows the tab menu; follows the active window. File Browser pane: file system tree (watches the disk), folder box with home / drives / typed path, parent folder, "show the active document's folder", double-click opens; context menu Open, Show This Folder Only, Open Containing Folder, Copy Path, Show Hidden Files, Refresh.
  - Editing: auto-indent on Enter (Options > Editing: none / keep / smart; smart indents after `{ ( [` and Python's `:`, lines up a typed `}` with its `{`, splits `{|}` onto three lines; brackets in comments/strings do not count). Window > Next/Previous Window (Ctrl+F6 / Ctrl+Shift+F6; Ctrl+Tab from QMdiArea), order by recent use or opening order (Options > General). Schemes may set `wordchars` (css, lisp, scheme, makefile, yaml, perl do); the importer keeps PN's `wordchars`.
  - Window icon menu: a transparency slider (0-90 %) for any document window; during an overlay it sets the overlay's transparency.
  - More schemes: Go (cpp lexer with Go words and raw strings), BASIC (FreeBASIC lexer, `.bas`/`.bi`), Visual Basic, VBScript, and Apache Velocity (`.vm`/`.vtl`) with our own lexer in `src/schemes/lexers/LexVelocity.cpp` (written against Lexilla's lexlib; `PnLexers::create` tries our lexers before Lexilla).
  - Open: PN's File Types (extension → scheme), Alternate Files, SmartStart and per-scheme keyword/style pages; style presets.

## Replace in Files (new; PN only has Find in Files)
Lives in the same Find dialog as a fourth tab: Find · Replace · Find in Files · **Replace in Files** (Search → Replace in Files, Ctrl+Shift+R; Ctrl+Shift+H is PN's Switch Header/Source).
- **Where**: folder (with subfolders on/off), current project, all open files, or current file's folder; file masks (`*.c;*.h`) and exclude masks (`.git;build;*.min.js`); optionally respect `.gitignore`.
- **What**: plain text, whole word, match case, regex (PCRE, one dialect for the editor and Find/Replace in Files: look-ahead/behind, named groups, `\p{L}`, PN's `\<` `\>`; replacement with `\1`/`$1`, `${name}`, `$&`, `\n`, `\t`, `\U…\E`/`\L…\E`/`\u`/`\l`), and optional case-preserving replace (foo→bar, Foo→Bar, FOO→BAR).
- **Preview first**: "Find All" fills the Find Results pane as a tree (file → matching lines) with a before/after view of each change. Tick or untick individual matches or whole files, then "Replace Selected". "Replace All" without preview is possible but asks for confirmation.
- **Open files**: files already open in an MDI window are changed in the editor buffer (one undo step per file, not saved automatically); other files are written to disk.
- **Safety**: keeps each file's encoding and line endings; skips binary and read-only files (listed in the results); optional backup (`.bak`, or one zip of all originals); **Undo Replace in Files** restores the last batch on disk.
- **Speed**: searches in a background thread with progress and Stop, so the UI stays responsive.
- **MCP**: `find_in_files` and `replace_in_files` (preview, then apply), so an AI can make project-wide edits that the user reviews in the Find Results pane before anything is written.

## File diff (new)
Files only (no folder compare). Main purpose: letting the AI show the user what it changed.
**Tools → Compare Files…** (Ctrl+Alt+D) opens a **Diff Result** window, an MDI child like any document, so it can be tiled, cascaded or maximised next to the files being compared.
- **What can be compared**: two files on disk · two open windows · current window vs its saved version on disk ("what did I change?") · current window vs clipboard · two files selected in Projects, File Browser or Find Results (context menu "Compare"). Drag-and-drop a second file onto the Diff window to swap it in.
- **Layout**: side by side (default) or inline/unified, toggled from the window's toolbar. Both sides use the normal Scintilla editor with the file's scheme, so syntax highlighting stays on.
- **Highlighting**: added, removed and changed lines get coloured backgrounds; changed characters within a line are highlighted more strongly; filler lines keep both sides aligned. Colours come from the theme, so night mode works here too.
- **Navigation**: synced scrolling; Next/Previous change (F7 / Shift+F7; F8 stays PN's Output pane); an overview bar beside the scrollbar shows where all changes are; status bar shows counts (e.g. "12 changes: +30 −8").
- **Merging**: copy a change left→right or right→left, or copy all; both sides editable; Save writes back to the original files (with the normal undo).
- **Options**: ignore whitespace (all / leading-trailing / changes in amount), ignore case, ignore line endings; recompare automatically when either side changes.
- **Export**: save or copy as unified diff (`.patch`).
- **Engine**: Myers diff with line hashing, run in a background thread for large files; a small vendored, permissively licensed library or our own implementation (BSD-compatible).
- **MCP**: `diff_files(a, b)` returns a unified diff or structured hunks, and can open the Diff Result window to show the user the changes.

## Minimap (new)
A narrow overview of the whole file on the right edge of each editor window (like VS Code's minimap or Notepad++'s Document Map). **View → Minimap** switches it for the active window, like Line Numbers; the option in Options → Defaults is the default for new windows, off by default (PN didn't have one).
- **How**: a picture. Every character is a small block in the colour of its style (from the editor's lexer and theme), drawn into an image that is made again only when the text, the styles or the scroll position change; showing it is one copy. Until 0.1.0 it was a second Scintilla view at minimum zoom: every repaint laid out and drew several hundred lines of real text, which made moving and switching windows slow.
- **Viewport**: the visible part of the file is shaded; click to jump, drag the shaded area to scroll; mouse wheel scrolls the editor.
- **Markers**: optional overlay of search hits, bookmarks and diff changes (shares the overview logic with the Diff Result window).
- **Options**: width, show only when the file is longer than the window, character rendering vs. blocks for very large files.
- **Speed**: created lazily when first shown; updates throttled while typing.
- **Done in M3**: view, shaded viewport, click/drag/wheel, follows splits and theme; width via setting `minimap/width`. Mark All hits, the selected word and highlight patterns show as coloured stretches. Bookmarks, diff changes and the "only when longer" option are open.

## Navigate Backward / Forward (new, PN issue #211)
- **What**: Edit > Navigate Backward (Alt+Left, mouse back button), Navigate Forward (Alt+Right, mouse forward button), Go to Last Edit (Ctrl+Shift+Q; again: the edit before). One history across all document windows, as in Visual Studio.
- **Recorded**: both ends of every caret move of more than 5 lines at once (Goto, Jump To, Find, Find Results/Output clicks, bookmarks, Ctrl+Home/End, Page Up/Down, Go to Definition, mouse clicks far away), window switches, and edited places. Not recorded: moves within 5 lines; a followed file's own scrolling; text loaded or reloaded from disk.
- **Rules**: a position within 5 lines of the current entry updates it instead of adding one; a place left again within 400 ms without an edit (held Page Down, a window switch followed by the jump in that window) is replaced by the next; Back from a place not yet in the history stores it first, so Forward returns to it; a new jump drops the forward part; 100 entries, 20 edit places.
- **How**: `src/features/NavHistory` (no Scintilla in it). MainWindow compares the caret with its last known place at every Scintilla update, so no jump site records anything itself. Positions follow the text through Scintilla's change notifications; a closed window's entries are removed.
- In a Diff window Alt+Left/Right copy changes; the two commands are disabled there (the mouse buttons still work).

## Tools and Output (PN, done in M3)
- **Tools → Add Tools…** edits PN's tool list (global, per scheme, all projects); stored as PN's `UserTools.xml` in the config dir, so PN files can be copied over (PN's numeric hotkeys are read too).
- Variables as PN: `%f %d %n %l %c %w %p %g %?` and `$(ProjectPath)` etc.; arguments are split like a shell (quotes, backslashes on Unix).
- Output goes to the Output pane (F8) or the window's own output (Shift+F8); compiler errors (GCC/Clang, MSVC, rustc, Python, Perl, Borland, lcc, or a custom pattern) are links that open the file at line/column. Text filters replace the selection (one undo step). **Tools → Stop Tools** (Ctrl+Shift+K) ends running tools.

## Text Clips (PN, done in M3)
- PN's `.clips` files; PN's clip libraries are built in (`:/clips/<scheme>/`), user sets in `<config>/clips/<scheme>/` override them by file name (editing a built-in set writes a user copy).
- Shortcut + Tab expands a clip; **Edit → Insert Text Clip** (Ctrl+Alt+Space) inserts the clip named by the word at the caret, or lists all clips of the scheme.
- Snippets: `$1`, `${1:default}`, mirrors, `$0`, `${PN_*}`/`${TM_*}` variables, `\` escapes; fields are boxed, Tab/Shift+Tab move, Esc ends. PN's script evaluation is not supported (no embedded Python).
- **Text Clips pane** (Alt+F7): follows the active scheme; Add/Edit/Remove Clip, Add/Remove Clip Set; double-click inserts.

## Projects (PN, done in M3)
- PN's `.pnproj` and `.ppg` (project group) files, read and written losslessly (unknown elements such as PN's user data are kept).
- **Projects pane** (Alt+F6) with PN's context menus for group, project, folder, magic folder and file; drag files/folders in from the file manager, drag nodes between folders; Compare two selected files.
- **Magic folders** mirror a folder on disk (include/exclude filters, excluded folders default `CVS;.svn;.hg;.git`), read lazily per sub folder; files and folders inside can be created, renamed and deleted (to the trash); open documents follow renames.
- File menu: New Project/Project Group, Open Project(s), Open Workspace, Save Workspace As, Close Project(s), Recent Projects. Open projects come back at the next start.
- The active project feeds tool variables, project tools, clip variables, Find in Files "Current Project Files" and the Find dialog's "Current project" scope (its open documents).
- Not carried over: PN's project templates and template-defined project properties (Properties shows name, path, file count and magic-folder filters).

## Scheme format (TOML)
- One file per language (`schemes/rust.toml`): lexer name, file extensions, keyword sets, style mapping, folding, comment tokens.
- Theme files (`themes/light.toml`, `themes/night.toml`) map semantic roles (keyword, string, comment, number, type, function, diff added/removed/changed…) to colours/fonts, so every language gets night mode for free.
- User overrides in the config dir; hot-reload on save.
- `pnqt --import-scheme old.scheme [--output-dir DIR] [--force]` converts PN's XML schemes (done in M4, `src/schemes/PnSchemeImport`): one TOML per `<language>`, keyword classes (with `include-class` and `master.scheme`), base languages, properties, folding flags, comment tokens; PN style classes (or style names) map to roles, PN's own colours are dropped (the theme decides); extensions from PN's `extmap.dat` next to the file, else from a built-in scheme of the same name. Writes to `<config>/schemes` and keeps existing files unless `--force`. Runs without a display.

## MCP server
Transport: stdio (when launched by an AI client) and local streamable HTTP on 127.0.0.1 (when the editor is already running). Off by default; enabled in Options.

Tools:
- **Documents**: list windows, read text/selection/cursor, file path, language.
- **Editing**: insert, replace range, apply unified diff, open, save, close.
- **Search**: find in files, replace in files (preview + apply).
- **Diff**: diff two files/windows; open the Diff Result window.
- **Tools/commands**: run a PN tool, read output pane, run any menu command by ID.
- **Projects**: list/browse/add/remove project files.
- **Settings**: get/set any option by registry ID; open Preferences at a given setting.
- **Guidance ("show me how")**: `highlight_ui(element)`, `show_steps([...])`: draws an overlay that highlights the real menu item, toolbar button, dialog field or pane, with a numbered callout ("1. Click Window → Tile"). Every UI element and setting has a stable ID so the AI can point at it. The AI can either perform each step while the user watches, or only point and let the user click.
- Guidance implemented (M6, `src/guidance`): `Guide` expands targets (`command:`, `setting:`, `pane:`, `menu:`, `widget:`, `option:`) into steps (menu titles → submenus → item, or one step on a visible toolbar button; Tools > Options → control; how to open a hidden pane), draws a pulsing ring (child of the host window: main window, open QMenu or the Options dialog; mouse passes through) and a numbered callout (Back / Next / Done / ✕, Esc). Point mode follows the user (menu aboutToShow, action triggered, Options opened by any route); perform mode does each step after ~1 s. Help > Show Me How... (Shift+F1) searches commands, settings and panes and starts the guide; MCP: list_ui_elements, highlight_ui, show_steps (perform needs Full control), clear_guidance.
- Safety: edits shown as undoable steps; optional confirm-before-write.
- Implemented (M5 part 1, `src/mcp`): `Mcp::Server` (JSON-RPC 2.0, protocol versions 2025-06-18 / 2025-03-26 / 2024-11-05, tool table with read/write flag, async replies), `HttpTransport` (POST /mcp on 127.0.0.1, JSON replies, `Mcp-Session-Id`, 202 for notifications, Host/Origin check, GET 405), `pnqt --mcp` stdio bridge to the HTTP endpoint (starts the editor if nothing answers). Options > MCP Server: access Off / Read only (default Off), port (7591). Read tools in `McpTools.cpp`; write tools are hidden and refused below "Full control". Status bar "MCP" label flashes on tool calls. M5 part 2: access "Full control" adds the write tools (`McpWriteTools.cpp`): documents (open/new/activate/save/close), edits (replace_text, replace_lines, insert_text, set_text, apply_patch via the tolerant `Patch` module, select, undo), run_command (after the reply, so dialogs do not block it), run_tool (exit code + output), replace_in_files (preview/apply, recorded for Undo Replace in Files), set_setting (not mcp.*), open_options, show_diff, add/remove project files. Option "Ask before each change" (Allow / Allow Until Restart / Deny, non-blocking). Every edit is one undo step, selected and scrolled into view. Details: `docs/mcp.md`.

## Startup budget
Lazy-create docks, the Find dialog, the Diff window and the preferences dialog; build the search index on first open; compile schemes to a binary cache; load only the schemes for open files; no plugins loaded at start; MCP server starts after the first paint.

## Milestones
1. CMake skeleton, main window, MDI, open/save, Scintilla + Lexilla, TOML schemes, night mode.
2. PN menus/toolbars/shortcuts, find/replace, recent files, Window menu.
3. Docks: output + tools, find in files, replace in files, text clips, projects; Diff Result window; minimap.
4. Settings registry, preferences dialog (PN layout) with quick search, keyboard mapping, PN .scheme importer.
5. MCP server: documents, editing, search/replace, diff, commands, projects, settings.
6. Guidance overlay ("show me how").
7. Packaging: AppImage/.deb for Linux, installer/zip for Windows.

## Platform decisions
- **Wayland + X11**: both supported from the start, main testing on X11. Nothing may require X11; optional X11 hints behind a runtime check are allowed (dark title bars via `_GTK_THEME_VARIANT`); the guidance overlay draws only inside the app's own windows (Wayland forbids drawing over other windows); floating-dock geometry restore is best effort on Wayland (no client-side window positioning). Wayland is checked before each release.
- **Scripting**: PyPN (embedded Python) is not carried over. A script hook replaces it: a user script receives the selection or document on stdin and its stdout replaces it; scripts are listed in the Scripts pane and the Tools menu. Record Script / Stop Recording record command IDs as a replayable macro. Larger automation goes through the MCP server. Embedded Lua or QJSEngine may be added later.
- **Platform-specific options**: the options tree is identical on all platforms, with a native backend per platform. File associations use the registry on Windows and a `.desktop` file + MIME entries in `~/.local/share` + `xdg-mime default` on Linux. The semi-transparent Find dialog uses `setWindowOpacity` and works everywhere. Options that only exist on one platform stay visible but disabled elsewhere, with a tooltip explaining why.
- **License**: BSD-3-Clause, like PN.
