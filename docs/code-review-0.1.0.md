# Code review before 0.1.0

Reviewed on 2026-12-05 at commit `f50120a` (139 commits, 29 Nov to 5 Dec 2026). Nothing in the code was changed for this review.

Scope: all of `src/` (46,500 lines), `tests/` (11,000 lines), the CMake files and the CI workflows. `third_party/` was not reviewed.

## 0. Status after the fix run (2026-12-05)

The "before 0.1.0" items were fixed in six commits, `dd84b2d` to `f44d197`. All 31 test programs pass, with new regression tests for the fixes. Line numbers in the rest of this report are from before the fixes.

| Finding | State |
|---|---|
| B1 Revert cuts at NUL | fixed (`SciUtil::setText` takes a length; also Diff, Follow, clip preview) |
| B2 Save As while following | fixed: writes a copy, the window keeps following |
| B3 Replace in Files corrupts non-text files | fixed: files the editor would open as bytes are skipped |
| B4 Offsets behind invalid UTF-8 | fixed for regex search/replace; Replace in Files skips such open documents with a reason |
| B5 Diff: NUL, binary, stale save | fixed: binary sides are write protected, Save refuses a source that changed |
| B10 Delete without trash | fixed: asks again before deleting for good |
| B11 Remove folder + child | fixed |
| B12 Second script drops the first one's result | fixed |
| B25 New Script with `../` | fixed |
| X1 Host/Origin check | fixed: exact match; missing Host and `Origin: null` refused |
| X2 No token | partly: only loopback peers, and POST must be `application/json`, which closes the browser path. There is still no token, so every local program can connect; `docs/mcp.md` and the help guide now say so. |
| X3 `perform` skips the confirmation | fixed |
| X4, X5 | documented in `docs/mcp.md` and the AI assistant guide |
| X7 Macro replay | fixed: only the messages recording can produce |
| B17 negative Content-Length | fixed (the batch count is still open) |
| C2 `if(LINUX)` | fixed |
| C4 ctags in CI | fixed |
| C5 Windows icon and version | added (`data/windows`), Qt translations go into the zip; builds in the Windows CI job |
| C1 Tests on Windows / current Qt | done (2026-12-06): an informative CI job runs the tests as a debug build with Qt 6.8.3 on Linux, and the job `Tests (Windows)` runs all 31 test programs with MSVC and universal-ctags. The tests no longer assume POSIX. The debug job found two out-of-range bugs (window arranger, MCP `set_text`), the Windows job four (ANSI conversion without the warning, Follow missing a replaced file, Use As Script saving scripts that could not run, File Browser not showing files under hidden folders); all fixed. The Windows tests run without a screen: the native look still needs a check on a real machine. |
| D1 to D6, D8, D10 (partly), D12 (file names), D23 (partly) | merged: `editor/SciUtil.h`, `TextFile::writeAtomic`, `TomlUtil::readFile`, `prefs/UserFiles.h`, `Keymap::plainText`, `MainWindow::compareWithSaved`, `Mcp::docProp`, `Scripts::safeFileName` |

Nothing is open from the "before 0.1.0" list. Everything under "After the release" in section 9 is open, apart from the helper merges above.

## 1. Verdict

**Overall: 7 out of 10.** The design ideas are better than the size of the two biggest classes suggests, and there is far less copied code than I expected from a codebase that grew this fast. What holds the rating down is the god class `MainWindow`, upward dependencies between the source folders, and a handful of data-loss and security defects that should be fixed before a public release.

| Area | Rating | In one sentence |
|---|---|---|
| Code duplication | 8 / 10 | Almost no copied blocks; what exists is many small helpers written again per file. |
| Architecture | 6 / 10 | Good central ideas (command table, options registry, one diff engine), but `MainWindow` and `EditorChild` do too much and the folders depend on each other in circles. |
| Style | 7 / 10 | Consistent and readable, modern Qt; a few very long functions and scattered magic numbers. |
| Tests | 7 / 10 | 31 test programs, all pass; strong convention tests; one 2,945-line test file and gaps in CI. |
| Release readiness | 5 / 10 | Three data-loss bugs and three MCP security defects are open (sections 7 and 8). |

The three things I would do first:

1. Fix the defects marked **before 0.1.0** in sections 7 and 8 (about ten items, most of them small).
2. Run the tests in CI on Windows and on a current Qt, because the Windows build ships untested today.
3. After the release, split `MainWindow` along the seams in section 4.1.

## 2. How this was reviewed

- I ran the existing test suite on the existing `build/` directory: 31 of 31 pass in 38 seconds.
- I ran a duplicate-block scan over `src/` and `tests/` (identical runs of lines after removing whitespace), and a scan for helper functions with the same name in several files.
- I mapped which source folder includes which.
- Five area reviews read the code in full: `app`; `editor` + `schemes` + `settings`; `features` + `diff` + `clips`; `mcp` + `guidance` + `session` + `tools` + `projects`; `prefs` + `help` + tests + build.
- I then re-read the code for the most serious findings myself.

Each bug and security finding carries one of three marks:

- **checked**: I re-read the code and the finding holds.
- **read**: found by reading the code in an area review; I did not re-check it.
- **suspected**: depends on runtime behaviour that nobody measured.

Nothing was reproduced in the running app. Line numbers are from commit `f50120a`.

## 3. Code duplication

### 3.1 What the scan found

The scan found only six places in `src/` where six or more lines are identical, and two in `tests/`:

| Lines | Where | What |
|---|---|---|
| 18 | `src/prefs/StylesPage.cpp:900` and `src/prefs/SchemeOptionsPage.cpp:714` | Cancel restores the user's theme and scheme files |
| 10 | `src/prefs/StylesPage.cpp:76` and `src/prefs/SchemeOptionsPage.cpp:51` | `readToml` |
| 7 + 6 | `src/mcp/McpWriteTools.cpp:812` and `src/mcp/McpTools.cpp:751` | building the search request for `replace_in_files` and `find_in_files` |
| 6 | `src/prefs/PairListPage.cpp:45` and `src/prefs/SchemeOptionsPage.cpp:124` | page scaffolding |
| 6 | `src/prefs/PreferencesDialog.cpp:334` and `:381` | page building |
| 8 | `tests/tst_mainwindow.cpp:2147` and `:2253` | file helper lambdas |

That is a very good result for 46,500 lines. The real duplication is of a different kind: small helpers and medium-sized patterns that were written again where they were needed.

### 3.2 Small helpers written several times

| ID | Helper | Copies | Where |
|---|---|---|---|
| D1 | QColor to Scintilla colour (`bgr`, `toValue`, `rgb`) | 8 | `schemes/StyleApplier.cpp:~22`, `features/OverlaySession.cpp:46`, `diff/DiffWindow.cpp:41`, `tools/Output.cpp:144`, `editor/Fade.cpp:60`, `features/HighlightPatterns.cpp:30`, inline in `editor/CharInfo.cpp:284` and `clips/ClipSession.cpp:171` |
| D2 | Scintilla colour to QColor (`fromBgr`) | 4 | `editor/Exporter.cpp:21`, `editor/Minimap.cpp:15`, `editor/ByteView.cpp:291`, `editor/Fade.cpp:59` |
| D3 | Whole document or a range as bytes | 7 + inline | `editor/EditorCommands.cpp:48` and `:157`, `features/EncodingFixes.cpp:117`, `mcp/McpTools.cpp:161`, `clips/ClipSession.cpp:34`, `diff/DiffWindow.cpp:73`, `features/Search.cpp:60`, four inline uses in `editor/EditorChild.cpp` |
| D4 | Line-ending mode to string | 6 | `features/FileReplace.cpp:18`, `diff/DiffWindow.cpp:46`, `features/Follow.cpp:144`, `clips/ClipSession.cpp:25`, `editor/EditorCommands.cpp:39`, `editor/EditorChild.cpp:70` |
| D5 | Write a file with `QSaveFile` and report the error | 5 named + 19 sites | `session/SessionStore.cpp:45` (`writeAtomic`), `features/FileReplace.cpp:67`, `tools/Tool.cpp:197`, `projects/Project.cpp:408` and `:508`, `clips/TextClips.cpp:198`, `diff/DiffWindow.cpp:967` |
| D6 | Strip `&` and `...` from a menu text | 5 + 19 `remove('&')` | `app/MainWindow.cpp:1494`, `3891`, `4336`, `5369`, `5521`; `Prefs::Keymap::displayName` (`prefs/Keymap.cpp:134`) and `Option::plainLabel` (`prefs/Registry.cpp:15`) already do this |
| D7 | File-local `tr()` helper | 12 | one per file, e.g. `features/Tags.cpp:23`, `mcp/Patch.cpp:18` (each needs its own context, so this one is acceptable) |
| D8 | `utf8Of`, `latinLetter` | 2 | `features/EncodingFixes.cpp:22` and `editor/CharInfo.cpp:251` |
| D9 | `QIcon::fromTheme` with fallback | 10 | `app/MainWindow.cpp:128`, `app/OpenFilesPane.cpp:16`, `app/FileBrowserPane.cpp` and seven more |
| D10 | Reading a text cast for Scintilla | 58 | `sci->send(msg, n, reinterpret_cast<sptr_t>(text.constData()))` is written out 58 times; Scintilla's own `sends()` is used only 11 times |

One header `editor/SciUtil.h` (colours, text and range, line endings, a typed `send` for strings) and one `Files::writeAtomic` would remove D1 to D5 and D10.

### 3.3 Patterns repeated at a larger scale

| ID | Pattern | Where | Note |
|---|---|---|---|
| D11 | Eight lazy pane getters with the same skeleton, plus the toggle actions and `createPanes` as two more lists of the same panes | `app/MainWindow.cpp:2621`, `2643`, `2659`, `2679`, `2988`, `3188`, `4118`, `4799`; toggles at `736`–`852`; `createPanes` at `402` | One pane table (id, dock name, area, factory) replaces all three. |
| D12 | Recent files and recent projects menus | `app/MainWindow.cpp:1815`–`1845` and `5154`–`5187` | Near-identical. |
| D13 | Registering an MDI window | `addChild` (`app/MainWindow.cpp:2051`) and `openDiff` (`:4075`) | Already diverged: only `addChild` honours `general.maximizeNew`. |
| D14 | "Send selection or document to a process, replace it with the output unless the document changed" | `runScript` (`app/MainWindow.cpp:2699`) and `runTool` (`:4394`) | One compares the full text, the other a fingerprint. |
| D15 | Three process wrappers | `tools/ToolRunner.cpp:8`, `tools/Scripts.cpp:240`, `features/Tags.cpp:267` | Each has its own start-failure, stdin and kill handling. |
| D16 | Two overlay implementations | `features/OverlaySession` (two MDI windows) and `DiffWindow::ViewMode::Overlay` (`diff/DiffWindow.cpp:326`–`420`) | Marker numbers, colours, re-diff timer, scroll sync and next/previous difference all exist twice. |
| D17 | Reading a file from disk into the editor | `editor/EditorChild.cpp:1183` (load), `1239` (revert), `1296` (saveTo), `1962` (loadDiskVersion) | `diskStateOf()` at `:1752` exists but the others do not use it. The copies differ in ways that are bugs (B1, B6). |
| D18 | Reading a style table from TOML | `schemes/Scheme.cpp:~101` and `schemes/Theme.cpp:~131` | Different error handling: a bad colour is ignored in a scheme and fails the file in a theme. |
| D19 | Ignore-whitespace and ignore-case for diffs | `mcp/McpTools.cpp:825` and `diff/DiffWindow.cpp:591` | Different methods, so MCP `diff` and the Diff window can disagree on non-ASCII text. |
| D20 | Binary file detection | `features/FileSearch.cpp:448` (NUL in the first 8,000 bytes) and `TextFile::looksBinary` (`editor/TextFile.cpp:155`, 64 KB plus control-byte ratio) | The gap between the two is bug B3. |
| D21 | MCP tool preamble | about 25 times in `mcp/McpTools.cpp` and `mcp/McpWriteTools.cpp` | `QString error; EditorChild *e = findDocument(...); if (!e) return reply({}, error);` |
| D22 | Hand-rolled `QXmlStreamReader` loops | `tools/Tool.cpp:75`, `projects/Project.cpp:268` and `:522`, `projects/ProjectTemplate.cpp:107`, `clips/TextClips.cpp:23` | Acceptable; the shared part is small. |
| D23 | Options pages: colour swatch three times, light/night copy three times, TOML writing three times | `prefs/PreferencesDialog.cpp:494`, `prefs/StylesPage.cpp:111`, `704`, `783`, `867`, `prefs/SchemeOptionsPage.cpp:493`, `~641`, `669` | |
| D24 | Tree pane scaffolding | `tools/ScriptsPane.cpp:22`, `projects/ProjectsPane.cpp:465`, `clips/ClipsPane.cpp:150`, `features/TagsPane.cpp:83`, `app/FileBrowserPane.cpp:66` | Small per pane; low priority. |

### 3.4 Duplication in the tests

| ID | What | Copies |
|---|---|---|
| T1 | "Write a temp file" helper | 16 named copies and about 34 inline blocks; `tst_mainwindow.cpp:117`, `tst_session.cpp:45` and `tst_byteview.cpp:35` are identical |
| T2 | Set or read the editor text | 9 helpers; raw `SCI_SETTEXT` 45 times in 12 files |
| T3 | Fixture start (`SchemeRegistry::load`, `ThemeManager::init`) | 14 files; "new MainWindow, show, wait" in 6; "savepoint on all editors, delete" in 4 |
| T4 | Driver for a modal dialog | about 20 hand-written `QTimer::singleShot` blocks in `tst_mainwindow.cpp`; `uitour.h:83` already has a better polling version |
| T5 | Screenshot block behind `PNQT_SHOTS` | 28 |
| T6 | Menu and widget walkers | three near-copies in `tst_i18n.cpp:103`, `tst_mnemonics.cpp:53`, `tst_help.cpp:89` |

One `tests/testutil.h` would hold all of these.

## 4. Architecture

### 4.1 `MainWindow` is a god class

`src/app/MainWindow.cpp` has 5,645 lines, about 150 member functions and about 110 data members. `MainWindow.h` includes 12 project headers, so almost any change recompiles the largest file. `createCommands()` alone is 647 lines.

It can be split along these seams without changing behaviour:

| Group | Lines in `MainWindow.cpp` | About | Possible home |
|---|---|---|---|
| Command table | 516–1163 | 650 | `Commands.cpp`, one function per menu |
| Menus and toolbars | 1165–1687 | 520 | `MenuBuilder`, `ToolbarController` |
| Find, Replace, Find in Files | 3188–3695 | 510 | `SearchController` |
| Opening documents, properties | 2051–2575 | 520 | `DocumentManager` |
| Tools, option pages, associations | 4118–4526 | 410 | `ToolController`, `OptionPages.cpp` |
| Projects and sessions UI | 4799–5187 | 390 | `ProjectController` |
| Scripts and macros | 2694–2986 | 290 | `ScriptController` |
| Panes | 2595–2692 and the getters | 250 | `PaneManager` (see D11) |
| Window arranging | 3697–3858, 5578–5645 | 230 | `MdiLayout` |
| Command bar | 5364–5574 | 210 | `editor/CommandLineInterpreter` |
| Tags | 2988–3186 | 200 | `TagsController` |
| Status bar | 152–258, 4656–4731 | 180 | `StatusBarController` |
| Disk watching | 1971–2049 | 80 | `DiskWatcher` |

Starting with the command table, search, panes, scripts and tools moves about 2,000 lines.

### 4.2 `EditorChild` has nine jobs

`src/editor/EditorChild.cpp` has 2,045 lines and about 110 methods. The two largest separable parts are file I/O with disk watching (lines 1183–1513, 1752–1777, 1882–1984; about 450 lines) and session state (1130–1181, 1516–1750; about 290 lines). Typing helpers, clips and autocomplete, overlay, split views, margins and the info bar are the rest.

### 4.3 The folders depend on each other in circles

`CLAUDE.md` describes a layering with `settings` at the bottom and `app` at the top. In the code, lower folders include higher ones:

| From | Includes | Where |
|---|---|---|
| `editor` | `app/FileDialogs.h`, `clips/`, `features/{Search,Follow,OverlaySession}.h`, `tools/Output.h` | `editor/EditorChild.cpp:5`–`22`, `editor/EditorChild.h:4` |
| `editor` | `features/LineDiff.h` | `editor/Fade.cpp:3` |
| `schemes` | `editor/Fade.h`, `editor/CharInfo.h`, `editor/ScrollWidth.h`, `features/HighlightPatterns.h` | `schemes/StyleApplier.cpp:7`–`10` |
| `schemes` | `app/WindowFrame.h` | `schemes/ThemeManager.cpp:3` |
| `schemes` | `prefs/ColourPair` | `schemes/PnSchemeImport.cpp:212` |
| `features` and `diff` | each other | `features/OverlaySession.cpp:3`, `diff/DiffLayout.h:3` |
| `editor/TextFile` | reads an option inside `ansiCodec()` | `editor/TextFile.cpp:22` |

Everything is one static library, so this compiles. The cost is that nothing can be tested or reused without everything else. `LineDiff` and `DiffLayout` belong below `editor`; the Fade, CharInfo and HighlightPatterns setup belongs in `EditorChild`, not in `StyleApplier`.

### 4.4 Other structural points

| ID | Finding | Where |
|---|---|---|
| A1 | `SessionManager` is a `friend` of `MainWindow` and touches `m_mdi`, `m_tabs`, `m_restoring`, `m_workspace` and others at about 20 places. A narrow interface would do. | `app/MainWindow.h:65`, `session/SessionManager.cpp` |
| A2 | Two process-wide hooks capture `this` and are never cleared; `registerOptionPages` uses `static bool done`, so a second `MainWindow` gets pages bound to the first. No effect in the app (one window), but twelve test files create main windows. | `app/MainWindow.cpp:328`, `330`, `4181` |
| A3 | "Cancelled" is detected by comparing translated strings from two translation contexts. It works only while both translations are the same word. | `app/MainWindow.cpp:608`, `5141`; `session/SessionManager.cpp:492` |
| A4 | About 27 dynamic properties (`pnqtDescription`, `pnqtReason`, `pnqtNormalGeometry`, ...) act as an untyped protocol between modules. | throughout `app/` |
| A5 | Some settings bypass the options registry and repeat their defaults as literals, so the options search and MCP cannot see them. | `features/FindDialog.cpp:203`, `447`; `editor/Minimap.cpp:24`; `schemes/ThemeManager.cpp:28`–`30`; 14 uses in `app/MainWindow.cpp` |
| A6 | An unknown option id is caught only by `Q_ASSERT`. Release builds return `false` or `0` for a typo and no test notices. | `prefs/Registry.cpp:96` |
| A7 | One coarse `stateChanged` signal fires on every caret move and from about 30 setters; every listener refreshes everything. `updateCommandStates` then rebuilds every tooltip, with two regular expressions per action. Performance effect not measured. | `editor/EditorChild.cpp:372`, `app/MainWindow.cpp:3891`, `3906` |
| A8 | `StyleApplier::apply` creates a new lexer and re-lexes the whole document, per view, when any of 18 options changes (for example caret slop). | `schemes/StyleApplier.cpp:209`, `editor/EditorChild.cpp:127` |
| A9 | Work on the UI thread: `FileReplace::apply` (no progress, no cancel), the diff after every edit, Follow's file reads, the `xdg-mime` calls at startup. `Searcher::start` waits for the old thread on the UI thread. | `app/MainWindow.cpp:3364`, `diff/DiffWindow.cpp:585`, `features/Follow.cpp:330`, `features/FileSearch.cpp:404` |
| A10 | The two MCP register functions are 848 and 834 lines of inline tool definitions. Arguments are not checked against the declared schema (`required` is ignored, types are coerced). | `mcp/McpTools.cpp:254`, `mcp/McpWriteTools.cpp:186` |
| A11 | Scintilla indicator and marker numbers are allocated in nine files with no central table. No conflict today, but markers 21 and 22 are Scintilla's change-history markers, which would clash if change history is ever turned on. | `features/Search.h:42`, `diff/DiffWindow.cpp:35`–`38`, `editor/EditorCommands.h:30`, `clips/ClipSession.cpp:17`, `editor/Fade.h:26`, `features/HighlightPatterns.h:17`, `editor/CharInfo.h:48`, `features/OverlaySession.cpp:19` |
| A12 | Cancel behaves differently across Options pages: registry options, Keyboard and Styles revert; File Types, SmartStart and Alternate Files save at once; Tools and Integration apply only on OK. | `prefs/PairListPage.cpp:~160` |

### 4.5 What is done well

- **The command model.** Every command is a `QAction` with a stable id, registered through `cmd`/`docCmd`/`sciCmd`/`later`. Keyboard mapping, macros, MCP, tooltips and the "why is this disabled" texts all come from that one table.
- **The options registry.** I cross-checked every `Prefs::flag/number/text` call against the declarations: no undeclared ids, no duplicates, and only two declared options that are never read (both intentionally unavailable).
- **One diff engine and one row-layout module**, used by the Diff window, the overlay, partial reload and MCP.
- **The search thread.** Generation counter, shared cancel flag, queued delivery, destructor waits.
- **Replace in Files safety.** Fingerprint per file between preview and apply, `QSaveFile`, encoding check, line endings kept, undo verifies the bytes first.
- **MCP structure.** One tool record, one dispatch, one access gate keyed on `writes`, one confirmation wrapper. Off by default, bound to loopback only.
- **No shell anywhere.** Tools, scripts, ctags and `xdg-mime` are all started with argument lists.
- **Pure modules.** `TextFile`, `LineDiff`, `Regex`, `WindowArranger`, `CommandLine::parse`, `FileSearch` and `TextClips::parse` have no widgets and are tested directly.
- **Startup discipline.** Panes, dialogs, MCP and the disk watcher are created late.
- **Session durability.** Atomic writes, a backup of the last readable file, lock with stale detection.

## 5. Style

The code reads as if one person wrote it: consistent naming, new-style connects only (one `SIGNAL`/`SLOT` use in all of `src/`), no `goto`, two `TODO`/`FIXME` comments in total, `QPointer` used around most asynchronous work, and every interface text goes through `tr()`.

Findings:

| ID | Finding | Where |
|---|---|---|
| S1 | Very long functions | `registerReadTools` 848 lines, `registerWriteTools` 834, `MainWindow::createCommands` 647, `declareOptions` 617, `MainWindow` constructor 255, `SchemeOptionsPage` constructor 241, LexVelocity `colourise` 213, `createMenus` 187, `FindDialog` constructor 186, `StylesPage::buildColumn` 171, `ProjectsPane::contextMenu` 159, `runCommandLine` 156 |
| S2 | Unnamed timing constants | 200, 150, 1200, 1500, 20000, 60000 ms in `app/MainWindow.cpp`; 1500/5000/300000/15000 ms in `mcp/McpServer.cpp:425`–`481` |
| S3 | Hard-coded colours that ignore the theme | `app/MainWindow.cpp:218`, `1631`, `4718`, `5330`; `app/IntegrationPage.cpp`; `editor/EditorChild.cpp:1833`; `features/QuickFindBar.cpp:74`; `features/Follow.cpp:462` |
| S4 | Shortcuts written into tooltips, wrong after the user remaps keys | `app/MainWindow.cpp:1377`, `1572`, `1579`, `4217`; `app/FocusMode.cpp:115` |
| S5 | `MainWindow.h` switches between `public:` and `private:` eight times, forward-declares `QLabel` twice and has a doubled comment on `m_statusPending`; `MainWindow.cpp` includes five headers twice | `app/MainWindow.h`, `app/MainWindow.cpp:1`–`118` |
| S6 | Wording differs: "write protected (File > Write Protect)" and "write-protected (File > Write protect)" | `app/MainWindow.cpp:2500`, `3943`, `3975` |
| S7 | Plurals by `== 1 ?` where the rest of the file uses `%n` | `app/MainWindow.cpp:~3345`–`3375` |
| S8 | Error reporting differs per module: `-1`/`-2`, an enum, an empty vector, `QString *error`. JSON-RPC errors are mixed too (unknown tool is -32602, access denied is a tool result, the bridge uses -32000). | `features/Search.cpp`, `features/FileSearch.cpp`, `mcp/McpServer.cpp` |
| S9 | `OpenFilesPane::update(QMdiSubWindow*)` hides `QWidget::update()` | `app/OpenFilesPane.h:30` |
| S10 | Const getters load the document through `const_cast` | `editor/EditorChild.h` (`loadIfPending`) |
| S11 | QuickFindBar: object names in two spellings (`quickfind`, `quickFind.message`); its checkboxes and buttons have no object name, so F1 cannot find them | `features/QuickFindBar.cpp:13`, `25`, `41`, `53` |
| S12 | Dead or leftover code: `hasDefault` parameter (`clips/TextClips.cpp:269`), `options` in `FileReplace::undo` (`:184`), descriptions set twice for `diff.next`, `diff.previous`, `window.stopOverlay` (`app/MainWindow.cpp:1022` and `1145`), `qDebug()` in `tests/tst_mainwindow.cpp:588` and `592` | |
| S13 | Test slot names carry work-batch letters: `dialogsC`, `menusE`, `panesF`, `dockLayoutF` | `tests/tst_mainwindow.cpp` |
| S14 | Three argument parsers in `main.cpp` | `src/main.cpp` |

Stale comments and documentation:

- `CLAUDE.md` says `src/{app,editor,schemes,settings}` make up `pnqt_core`; it is fourteen folders now.
- `CLAUDE.md` and `docs/development.md` mention a scheme cache. There is none in `src/schemes`: all built-in TOML files are parsed at every start.
- `CLAUDE.md` lists File Types, Alternate Files, SmartStart and per-scheme keywords as open; `PairListPage` and `SchemeOptionsPage` implement them.
- `CLAUDE.md` plans a MinGW cross-compile; CI builds Windows with MSVC.
- `docs/development.md` puts the guidance overlay under `mcp/` and the minimap under `features/`; they are in `guidance/` and `editor/`.
- `settings/Settings.h:9` says `%APPDATA%`; the code uses the location that is `%LOCALAPPDATA%` on Windows. `Settings.h:12`, `features/LineDiff.h:10` and `prefs/Registry.h:14` still talk about future milestones.

## 6. Tests, build and CI

### 6.1 Tests

There are 30 test programs with about 290 test functions: roughly half are pure unit tests, about eight work on single widgets, and seven start the whole main window.

The convention tests are the best part: `tst_i18n` fails on any untranslatable text, `tst_mnemonics` on a doubled Alt letter per language, `tst_help` on a missing help entry or a disabled control without a reason, `tst_schemes` checks every scheme against Lexilla, and `tst_prefs` checks the option declarations. These keep rules alive that would otherwise decay.

| ID | Finding | Where |
|---|---|---|
| Q1 | `tst_mainwindow.cpp` is a monolith: 2,945 lines, 48 functions, one shared `MainWindow`, no `init()`/`cleanup()`. Cleanup sits at the end of each function and is skipped when a check fails, so one failure cascades. It also covers features that have their own test files. | `tests/tst_mainwindow.cpp` |
| Q2 | The config directory persists between runs (`build/tests/config-<name>`), and direct runs share a fixed `/tmp/pnqt-test-config`. Results can depend on earlier runs. A temporary directory per process would fix it. | `tests/testconfig.h:15` |
| Q3 | Thirteen unconditional fixed sleeps and two wall-clock limits (20 MB in under 500 ms; under 1,500 ms) that can fail on a loaded machine. Polling is used far more often (104 `QTRY_*`), which is good. | `tests/tst_minimap.cpp:118`, `tests/tst_windowarranger.cpp:155`, `tests/tst_follow.cpp:305`–`339` |
| Q4 | No test touches `app/FileDialogs`, `app/IntegrationPage`, `app/WindowFrame`, `diff/CompareDialog`, `diff/DiffLayout` or `main.cpp`. `Keymap` and `Regex` are tested only through other tests. | |
| Q5 | The tests assume POSIX (`sh`, `/tmp`, `/home/u`) and cannot run on Windows as written. | `tests/tst_tools.cpp:177`, `tests/tst_scripts.cpp`, `tests/tst_mainwindow.cpp:390` |
| Q6 | The dialog list in `uitour.h` is kept by hand. A new dialog that is not added there escapes the i18n, mnemonic and help tests silently. | `tests/uitour.h:109`–`171` |
| Q7 | Only three data-driven tests. `tst_search`, `tst_editorcommands` and `tst_linediff` are natural candidates. | |

### 6.2 Build and CI

| ID | Finding | Where |
|---|---|---|
| C1 | **Tests run only on Ubuntu 24.04 with Qt 6.4.2 in Release.** The Windows job (MSVC, Qt 6.8.3) and the AppImage job (Qt 6.8.3) build with tests off. So all Windows code and every `QT_VERSION >= 6.5` branch ship untested, and no assertion ever runs in CI. | `.github/workflows/build.yml:32`, `64`, `93` |
| C2 | `if(LINUX)` needs CMake 3.25, but the file asks for 3.21. With 3.21 to 3.24, D-Bus and xcb are silently not linked and nothing Linux-specific is installed. | `CMakeLists.txt:1`, `13`, `143`, `177` |
| C3 | Warnings (`-Wall -Wextra -Wpedantic`) are on for `pnqt_core` with GCC and Clang only. MSVC, `pnqt` itself and the tests get none. No `-Werror` in CI, no sanitizer option, no `.clang-format` or `.clang-tidy`. | `CMakeLists.txt:160` |
| C4 | The test job does not install `universal-ctags`, so the Tags tests are always skipped in CI. | `.github/workflows/build.yml` |
| C5 | Windows packaging: no `.rc` or `.ico`, so the exe has no icon and no version info. `windeployqt --no-translations` probably leaves Qt's own buttons English in the German UI (suspected). | |
| C6 | `linuxdeploy` is downloaded from the `continuous` tag without a checksum. | `.github/workflows/build.yml` |
| C7 | `PNQT_VERSION` is a public compile definition, so a version bump recompiles everything. Nothing checks that the release tag equals the CMake version. | `CMakeLists.txt:141` |

## 7. Bugs found (not fixed)

"Before 0.1.0" marks what I would fix before a public release.

### 7.1 Data loss and corruption

| ID | Sev | Mark | Finding | Where | Before 0.1.0 |
|---|---|---|---|---|---|
| B1 | high | checked | **Revert cuts a file at its first NUL byte.** `revert()` uses `SCI_SETTEXT`, which stops at a NUL; `load()` correctly uses a length. The cut document is then marked as saved. Reached by File > Revert and by stopping Follow. | `editor/EditorChild.cpp:1261` | yes |
| B2 | medium | checked | **Save As while following** sets the document's path to the new file, then `save()` returns success without writing. The document now points at a file that does not exist. Save As is not disabled while following. | `editor/EditorChild.cpp:1313`–`1316`, `1386`–`1404`; `app/MainWindow.cpp:3984` | yes |
| B3 | high | checked | **Replace in Files can corrupt a non-text file.** A file with no NUL in its first 8,000 bytes passes the search probe. If `TextFile::decode` then flags it as binary, its raw bytes are passed through `QString::fromUtf8(...).toUtf8()`, which turns every invalid byte in the whole file into U+FFFD. The fingerprint check does not catch it. | `features/FileSearch.cpp:448`–`453`, `features/FileReplace.cpp:148`–`156` | yes |
| B4 | medium | read | Offsets go wrong in a document that holds invalid UTF-8 bytes (kept by design): regex Replace All, Mark All and Replace in Files on open documents compute positions from the decoded string, where one invalid byte counts as three. | `features/Search.cpp:68`–`108`, `features/FileReplace.cpp:108`–`116` | yes |
| B5 | medium | checked (the call), read (the rest) | The Diff window also uses `SCI_SETTEXT` (cut at NUL), does not check for binary files, and Save then writes the cut text back. Save also overwrites the source without checking whether it changed since the diff was opened. | `diff/DiffWindow.cpp:93`–`96`, `168`, `950`–`973`; also `features/Follow.cpp:203` | yes |
| B6 | medium | read | Revert and reload detect the encoding again. A file opened with a chosen encoding silently switches back. | `editor/EditorChild.cpp:1249`, `1969` | |
| B7 | medium | read | Saving uses `QSaveFile` without a direct-write fallback. A writable file in a folder where the user cannot create files cannot be saved; hard links and ownership are replaced. The backup copy result is not checked. | `editor/EditorChild.cpp:1284`–`1288` | |
| B8 | medium | read | UTF-16 files with unpaired surrogates or an odd trailing byte lose those bytes on a round trip, without a warning. | `editor/TextFile.cpp:73`–`77` | |
| B9 | medium | read | Replace in Files backups: `<file>.bak` is overwritten silently, so a second replace loses the true original. Undo leaves the `.bak` files. The undo data lives only in memory and is dropped even when files were skipped. | `features/FileReplace.cpp:165`, `app/MainWindow.cpp:3384` | |
| B10 | medium | checked | Projects: the prompt says "Move to the trash?", but when the trash is not available the code deletes for good, folders recursively, without asking again. | `projects/ProjectsPane.cpp:864`–`866` | yes |

### 7.2 Crashes and wrong behaviour

| ID | Sev | Mark | Finding | Where |
|---|---|---|---|---|
| B11 | medium | read | Projects > Remove with a folder and one of its children both selected: removing the folder destroys the child, then the loop uses the freed child. | `projects/ProjectsPane.cpp:843`–`855`, `1049`–`1051` |
| B12 | medium | checked | Starting a script while another runs: the new handler is connected first, `start()` fails, and `disconnect(this)` then also removes the running script's handler. Its result is dropped. | `app/MainWindow.cpp:2737`–`2803` |
| B13 | low–medium | read | A range-for builds each `QPointer` only when it is reached; if an earlier modal question closed a later editor, that is a dangling read. `showProperties` tests a raw pointer after a modal dialog. | `app/MainWindow.cpp:2045`, `2513` |
| B14 | low–medium | read | `SingleInstance`: when `listen()` fails it removes the server name unconditionally. Two instances starting together can take the socket of a live first instance. | `app/SingleInstance.cpp:63`–`66` |
| B15 | medium | suspected | Possible repaint loop: the character marks are cleared and refilled inside an `updateUi` handler, and each indicator change triggers the next `updateUi`. | `editor/CharInfo.cpp:297`–`345` |
| B16 | low–medium | suspected | `sendPostedEvents(nullptr, DeferredDelete)` flushes every pending `deleteLater` in the app; reachable from MCP `open_session` inside a message box handler. | `session/SessionManager.cpp:505` |
| B17 | low | read | MCP batch: an element with an `id` but no `method` is answered but not counted, so the HTTP reply can be cut short or sent twice. A negative `Content-Length` is accepted. | `mcp/McpServer.cpp:224`–`238`, `329`–`333` |
| B18 | low | read | `saveAs` for a session switches name and lock before saving; on failure the session stays renamed and locked. | `session/SessionManager.cpp:468`–`478` |
| B19 | low | read | `Patch::apply`: a removed line starting with `-- ` (SQL or Lua comment) followed by a `+++` or `@@` line is taken for a file header. | `mcp/Patch.cpp:100`–`105` |
| B20 | low | read | File Browser: `dir.startsWith(rootPath())` has no separator check, so `/home/user2` passes for root `/home/user`. | `app/FileBrowserPane.cpp:143` |
| B21 | low | read | Scheme `wordchars`: a range that ends at U+FFFF loops forever. LexVelocity: `strchr` with a code point styles some non-ASCII characters as operators. | `schemes/Scheme.cpp:29`, `schemes/lexers/LexVelocity.cpp:325` |
| B22 | low | read | Help language is resolved differently from the UI language, so the help can appear in another language than the interface. | `help/HelpIndex.cpp:36`–`47`, `app/Translation.cpp:26`–`35` |
| B23 | low | read | A theme created with Save As in Options survives Cancel. | `prefs/StylesPage.cpp:765`, `895` |
| B24 | low | read | Follow: lines written to the old file between the last poll and a rotation are lost; the held lines grow without limit while paused; log lines starting with "— " are taken for separators. | `features/Follow.cpp:239`, `334`–`383` |
| B25 | low | read | `newScript` accepts `../` in the name and writes outside the scripts folder; the two sibling functions sanitise. | `app/MainWindow.cpp:~2955` |

### 7.3 Large files and long waits

| ID | Sev | Mark | Finding | Where |
|---|---|---|---|---|
| B26 | medium | read | No large-file guard. Loading reads the whole file, keeps a decoded copy, hashes it and lexes it. Autocomplete copies the whole document on every typed character. | `editor/EditorChild.cpp:1190`, `editor/EditorCommands.cpp:520` |
| B27 | medium | read | Byte View on a file that is not UTF-8 builds three per-character lists (about 20 bytes per character) on every change. | `editor/ByteView.cpp:107`–`142` |
| B28 | medium | suspected | User regular expressions run on the UI thread with no limit: Find Next copies the whole document, the Follow filter and highlight patterns run per line. | `features/Search.cpp:138`–`179`, `features/Follow.cpp:392`, `features/HighlightPatterns.cpp:96` |
| B29 | low | read | The ctags check can block the UI for up to 8 seconds; an MCP `run_tool` on a tool that never exits never replies. | `features/Tags.cpp:71`–`79`, `mcp/McpWriteTools.cpp:772` |

## 8. Security findings (not fixed)

The MCP server is off by default and listens on loopback only. The findings below apply once the user turns it on.

| ID | Sev | Mark | Finding | Where | Before 0.1.0 |
|---|---|---|---|---|---|
| X1 | high | checked | **The Host and Origin check uses `startsWith`.** `localhost.evil.com` and `127.0.0.1.evil.com` pass, so the protection against DNS rebinding can be bypassed by a web page. In Read only mode that page can read any file the user can read (X5); in Full control it can do more. | `mcp/McpServer.cpp:343`–`357` | yes |
| X2 | high | checked | **No access token.** Any local process, and any other local user, can use the server. An empty Host and `Origin: null` are accepted and the content type is not checked, so a sandboxed iframe can send a blind POST that runs write tools in Full control. | `mcp/McpServer.cpp:347`–`374` | yes |
| X3 | high | checked | **`perform: true` in `highlight_ui` and `show_steps` skips "ask before changes".** The tools are registered as not writing, check only for Full control and then trigger any command. | `mcp/McpTools.cpp:1002`–`1014`, `guidance/Guidance.cpp:665`–`682` | yes |
| X4 | medium | checked (the guard), read (the rest) | **Full control equals shell access, which the docs do not say.** Only `mcp.*` settings are blocked. `set_setting tags.ctags=<program>` followed by `list_symbols` runs that program; `save_document` writes any path, including the tools file and the scripts folder. | `mcp/McpWriteTools.cpp:895`, `464`–`470`; `features/Tags.cpp:48` | document it |
| X5 | medium | read | Read only mode can read any file through `get_new_lines`, `diff` and `find_in_files`. There is no path limit. | `mcp/McpTools.cpp:141`–`146`, `549`–`575`, `755`–`770` | document it |
| X6 | medium | read | "Allow Until Restart" is one flag for all write tools including `run_tool`, and it is not reset when the access level changes. | `mcp/McpWriteTools.cpp:138`, `157` | |
| X7 | medium | checked | **Macro replay sends any Scintilla message** with parameters taken from the `.pnmacro` JSON file. Messages that take a pointer mean memory corruption from a file that looks like data. Replay should accept only the messages that recording can produce. | `app/MainWindow.cpp:2831`–`2837`, `tools/Scripts.cpp:219`–`231` | yes |
| X8 | medium | read | Tool variables are expanded before the command line is split into arguments. A file name or project property with spaces or quotes splits into extra arguments. No shell is involved. | `tools/ToolRunner.cpp:43`–`49` | |
| X9 | low | read | Session files: buffer and undo file names from `session.json` are used unchecked, so `../` can read any file into a document. Needs a foreign session folder. | `session/SessionStore.cpp:151`–`160` | |
| X10 | low | read | The generated `.desktop` file does not escape the program path as the specification requires; extension input is not checked for `/` or `;`. | `app/FileAssociations.cpp`, `app/IntegrationPage.cpp` | |
| X11 | low | read | ctags is started without `--options=NONE`, so a `.ctags.d` folder in the working directory is honoured (suspected impact). | `features/Tags.cpp:255`–`270` | |

Checked and found sound: directory walks do not follow directory symlinks; clip, project and scheme files are parsed with `QXmlStreamReader` and execute nothing; `names.z` is a compiled-in resource; both custom lexers guard every index; the single-instance socket is per user.

## 9. What I would do, in order

### Before 0.1.0

1. Fix B1, B2, B3, B5 and B10 (data loss). B1 is a one-line change; B3 means skipping files where `decode().binary` is set and using `TextFile::looksBinary` in the search.
2. Fix X1 (exact host match), X3 (route `perform` through the confirmation) and X7 (whitelist for macro replay). Add a token for X2, or state the limit clearly in `docs/mcp.md` together with X4 and X5.
3. Fix B4, or refuse regex replace on documents that hold invalid bytes.
4. Fix B11 and B12.
5. CI: run the tests on Windows and on Qt 6.8, add one Debug or sanitizer job, install `universal-ctags` (C1, C4). This needs Q5 solved for the tests that assume POSIX, or those tests skipped on Windows for now.
6. Raise `cmake_minimum_required` to 3.25 or stop using `LINUX` (C2).
7. Add the Windows icon and version resource (C5).

### After the release

8. Split `MainWindow`: command table, search, panes, scripts and tools first (section 4.1). Turn the pane getters into one table (D11).
9. Extract file I/O and session state from `EditorChild`; use one "read from disk" function for load, revert and reload (D17). This also removes the class of bug behind B1 and B6.
10. Add `editor/SciUtil.h` and one `SciIds.h` for indicator, marker and margin numbers (D1 to D4, D10, A11), and one atomic-write helper (D5).
11. Fix the layering: move `LineDiff` and `DiffLayout` below `editor`, move the Fade/CharInfo/HighlightPatterns calls out of `StyleApplier`, replace the `friend` with an interface (section 4.3, A1).
12. Tests: add `tests/testutil.h`, a temporary config directory per process, split `tst_mainwindow` by feature with per-test cleanup (T1 to T6, Q1, Q2).
13. MCP: one function per tool with a shared "with document" helper and real schema validation; share the search request builder and the diff normalisation with the UI (A10, D19, D21).
14. Merge the two overlay implementations or extract their shared part (D16); one process runner (D15).
15. Route the remaining direct settings reads through the registry and make an unknown option id fail loudly in release builds (A5, A6).
16. Replace the translated-string comparisons with a result type (A3); make Cancel uniform across the Options pages (A12).
17. Performance: split `stateChanged`, stop re-lexing on unrelated options, move Replace in Files and the diff off the UI thread, add a large-file policy (A7 to A9, B26 to B28).
18. Update `CLAUDE.md` and `docs/development.md` (section 5).
