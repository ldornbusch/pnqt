# Missing features and differences vs Programmer's Notepad 2.4

Audit of 2026-12-03: every menu and context menu, every Options page, every
dialog, pane, toolbar, tab bar, document window frame, status bar and command
line option of PN 2.4 (`/tmp/pn`, `pnwtl/pn.rc` and code) compared with PN-Qt.
Intentional PN-Qt additions (sessions, diff, overlay, minimap, MCP, Show Me
How, Replace in Files, ...) are not listed. Each entry: what PN does → what
PN-Qt does. `PN:` = `/tmp/pn/pnwtl/...`, otherwise paths are ours.

**Classic or Modern** (Options > General > Classic or Modern, added
2026-12-04): where PN-Qt deliberately behaves differently from PN 2.4, the PN
behavior can be switched back on there. Default: the PN-Qt behavior.

Status keys: **missing** (nothing there), **stub** (grayed "a later version"
placeholder), **partial** / **different** (exists but differs from PN).

---

## A. High priority (visible every day, PN default behavior)

1. ✅ *Done (`src/editor/MiniToolBar`).* **Mini editor toolbar per document window — missing.**
   PN shows a flat 17 px strip at the *bottom* of every document window, on by
   default (`PN: childfrm.cpp:196-204, 504`), six check buttons kept in sync with
   the View menu: Syntax highlighting, Word wrap, Line numbers, Visible
   whitespace, Visible line endings, Write protect (tooltips `pn.rc:1782-1800`).
   PN-Qt: option `interface.miniToolbar` exists but is disabled ("not
   available yet") and defaults to *off* (`src/prefs/Options.cpp:324`).
2. ✅ *Done (`DocumentTabStrip`).* **Tab strip buttons — different.** PN has fixed `[◄][►][×]` at the right end
   of the tab strip: scroll left/right (always visible, filled when tabs
   overflow) and one × that closes the *active* tab, with tooltips
   (`PN: controls/pntabcontrol.cpp:480-500, 663-760`). PN-Qt: a × on every tab,
   Qt's own scroll arrows only on overflow, no tooltips on them
   (`src/app/DocumentTabBar.cpp:10-19`) — also breaks our tooltip rule.
3. ✅ *Done (`DocumentTabStrip`).* **Tab strip double-click — missing.** PN: double-click a tab closes it,
   double-click the empty strip makes a new document (`PN: pntabs.h:59-70`).
4. ✅ *Done (`DocumentTabStrip`).* **Tab look — partial.** PN draws the selected tab bold and a read-only icon
   on the tab; PN-Qt has no bold selected tab and shows "[read only]" as text.
5. ✅ *Done (`EditorChild::checkDisk`).* **File changed on disk while running — missing.** PN checks every open file
   when the app is activated ("File Changed" prompt: reload Yes/No, "Do not
   check for updates to this file"; missing file → status message; read-only
   attribute changes picked up) (`PN: childfrm.cpp:2099-2170`). PN-Qt only
   compares during session restore (`src/session/SessionManager.cpp:635-675`).
6. ✅ *Done (`ToolbarDialog`).* **Customize Toolbar — stub** (`src/app/MainWindow.cpp:784`). PN's toolbar is
   user-adjustable (add/remove/reorder, saved) with extra buttons: New Project,
   New Project Group, Zoom In/Out, Record/Stop Recording, Revert and the six
   editor toggles (`PN: include/toolbar.h:45-61, 598-630`).
7. ✅ *Done.* **Status bar panes — partial.** PN: `[line:col] : lineCount` · Modified ·
   encoding · line endings · INS/OVR · message pane (menu help, selection
   length or "rectangular selection", MRU path on hover)
   (`PN: mainfrm.cpp:894-910, 1230-1255; textview.cpp:561-579`). PN-Qt is missing
   line count, Modified, INS/OVR and selection length.
8. ✅ *Done.* **Status bar double-click — missing.** PN: position pane opens Go To, INS
   pane toggles overtype (`PN: mainfrm.cpp:3426-3456`).
9. ✅ *Done (`SaveModifiedDialog`).* **Save Modified Items dialog — different.** PN asks once with a checklist
   (Name / Description / Last Modified, projects included, Yes/No/Cancel) on
   Close All / Close Others / Exit (`PN: TabbingFramework/TabbedMDISave.cpp:1163-1289`).
   PN-Qt asks file by file (`src/editor/EditorChild.cpp:1178-1190`).
10. ✅ *Done.* **Escape closes output panes — missing.** PN: Esc in the editor hides the
    per-window output, then Output, then Find Results
    (`PN: childfrm.cpp:2886-2895, mainfrm.cpp:1045-1060`).
11. ✅ *Done.* **Double-click on empty MDI area — missing.** PN runs Open (or New, setting
    MDIDoubleClickAction) (`PN: mainfrm.cpp:1027-1043`).
12. ✅ *Done.* **F6 / Shift+F6 next/previous pane — missing** (PN `ID_NEXT_PANE`/`ID_PREV_PANE`).

## B. Printing and export

13. ✅ *Done (`src/editor/Printing`): Scintilla draws the pages from a styled copy in the light theme (colors on white), header/footer with fields and rules as in PN, selection and page range; Qt's print dialog (native on Windows).* **Print (Ctrl+P) — stub** (`MainWindow.cpp:483`). PN: system print dialog
    with selection and page range, header/footer and margins from Page Setup
    (`PN: ScintillaImpl.cpp:1139-1450`). (PN has no print preview.)
14. ✅ *Done (`src/app/PageSetupDialog`), the same dialog on every platform. Differences: PN's "Printer..." button is a Printer combo; no paper "Source" (Qt cannot set trays reliably on CUPS); margins in mm (inches in US locales).* **Page Setup — stub** (`MainWindow.cpp:484`). PN dialog: paper,
    orientation, margins, header/footer with a field menu (%f %d %D %T %c %t %u
    %p %P) and Printer... (`PN: pn.rc:915-948, 503-521`).
15. ✅ *Done (`src/editor/Exporter`): HTML5 page with one CSS class per style, RTF with font and color tables; light theme colors.* **Export > As RTF / As HTML — stub** (`MainWindow.cpp:471-472`).
16. ✅ *Done: RTF plus an HTML fragment and plain text on the clipboard; nothing selected = the whole document.* **Copy as RTF (Ctrl+Alt+C) — stub** (`MainWindow.cpp:526`).

## C. Dialogs

17. ✅ *Done: Scheme, Line Endings (converts), Encoding, Tab Width editable; all but the scheme disabled when write protected (tooltip says why).* **File Properties — partial (read-only).** PN lets you change Scheme, Line
    Endings, Encoding and Tab Width there (`PN: docprops.cpp:139-161`).
18. ✅ *Done (`src/app/FileDialogs`): Qt's own file dialog everywhere (`AA_DontUseNativeDialogs`, decision 2026-12-04), Encoding combo (Automatic, UTF-8, UTF-16 BE/LE, UTF-8 No BOM, plus ANSI), filters per scheme.* **Open dialog Encoding combo — missing.** PN: Automatic / UTF-8 / UTF-16 BE /
    UTF-16 LE / UTF-8 No BOM (`PN: filedialogs.cpp:808-816`). PN-Qt also has no
    file-type filters in Open.
19. ✅ *Done: "No change / Ensure Windows / Unix / Macintosh Format" in Save As.* **Save As "File Format" combo — missing.** PN: No change / CR+LF / LF / CR
    (`PN: filedialogs.cpp:679-685`).
20. ✅ *Done, adapted: PN-Qt keeps the text as Unicode while editing (undo survives), so it only asks when changing to ANSI would lose characters; "Do not ask me again" = Options > Confirmations.* **Encoding conversion confirmation — missing.** PN asks before converting
    (Convert / Cancel, "Do not ask me again") (`PN: childfrm.cpp:3165-3195`).
21. ✅ *Done: Save As... / Overwrite / Cancel, then PN's second question if the protection cannot be removed.* **Save failed on write-protected file — partial.** PN offers Save As... /
    Overwrite (clears the read-only attribute); PN-Qt shows an error only.
22. ✅ *Done: PN's columns Parent | Tag | Line, kind icons (`Tags::kindIcon`), sorted by name, our fuzzy filter; signature in the tooltip (decision 2026-12-04).* **Jump To — different.** PN: 3 columns Tag / Parent / Line; PN-Qt: one
    column with a fuzzy filter.
23. ✅ *Done: a Scintilla editor with the clip set's scheme colors.* **Text Clip editor — partial.** PN edits the clip in a Scintilla editor;
    PN-Qt uses a plain text field.
24. ✅ *Done: templates as an icon list ("Empty Project" first).* **New Project — different.** PN: icon list of templates; PN-Qt: template
    combo.
25. ✅ *Done: page tree (General, template groups with their categories) beside the page, Help button.* **Project Properties — different.** No Help button; tabs instead of PN's
    group tree + property list.
26. ✅ *Done: "Not" (negative lookahead) in the regex helper, Tagged Expression 1-9 in the replace helper; "not found" stays in the status line, PN's message box is the option Options > General > Classic or Modern (decision 2026-12-04).* **Find dialog details — different.** Regex find helper lacks "Not"; replace
    helper offers `\0`–`\3` instead of tagged expressions 1–9
    (`src/features/FindDialog.cpp:240-252`). Not found / bad regex goes to the
    status line instead of a message box (fine, but different).
27. ✅ *Done.* **Go To Line** dialog title "Go To" instead of "Go To Line" (cosmetic).

## D. Options pages

28. ✅ *Done: "Base Style Settings" groups for light and night mode (cursor, selection back/fore, indentation guides, Mark All, selected word, template field, current line, long line); empty = the theme's color, so PN's "Don't change the foreground" = leave Selection foreground empty.* **Fonts and Colors (top page) — partial.** PN's "Base Style Settings" has
    no UI here for: Cursor color, Indentation Guides color, Selection
    Background, Selection Foreground + "Don't change the foreground", Mark All
    highlight, Selected Word highlight, Template Field (`PN: pn.rc:687-695`).
    The values exist in the theme TOML `[editor]` table, but only by editing files.
29. ✅ *Done: own font + size per style (inherited by sub-roles), preview, presets = themes: Load... (a .toml theme) and Save As... (a new theme). PN's preset files (.xml) are not read.* **Fonts and Colors > Styles — partial.** Missing per-style Font and Size,
    the style preview, and Presets (combo + Load + Save) (`PN: pn.rc:1283-1303`).
30. ✅ *Done, adapted to roles: scheme combo with tabs Styles (lexer style -> role), Keywords (sets, Sort, Reset) and More Options (Override indentation: defaults / tabs / spaces + tab width). Saved as the user's copy of the scheme. Per-language colors (decided 2026-12-04): "Own colors for this language" per style with Light | → ← | Night, saved as `[colors.light]`/`[colors.night]` in the user's scheme copy; the PN importer keeps PN's colors (night adjusted). All color settings now show light and night side by side with copy arrows (Styles page, Base Style Settings, Window Background).* **Fonts and Colors > Advanced — missing page.** PN: scheme combo with tabs
    Styles (per-scheme style tree with font/size/colors/preview), Keywords
    (keyword sets in an editor, Reset, Sort) and More Options (per-scheme
    cursor/selection/indent-guide colors, Override Indentation: none / tabs /
    spaces) (`PN: pn.rc:711-753, 894-913`).
31. ✅ *Done (`src/schemes/FileAssoc`, Files page): Match = extension, file name or wildcard.* **Files — partial.** Missing the File Types list (Match | Scheme, Add / Edit
    / Remove, editor dialog) — user extension/filename → scheme mapping
    (`PN: pn.rc:1216-1245`).
32. ✅ *Done: PN's phrases + shebangs, Reset; also for opened files of unknown type (first line).* **Files > New Files — partial.** Missing SmartStart: enable checkbox, list
    Starting Phrase | Scheme with Add / Edit / Remove, editor dialog; typing a
    phrase like `<?php` or `#!/usr/bin/env python` in a new document switches
    the scheme (`PN: pn.rc:836-857, smartstart.cpp:100-107`).
33. ✅ *Done.* **Files > Alternate Files — missing page.** PN: list of extension pairs
    (e.g. `.cpp;.cxx;.c;.cc` ↔ `.h;.hpp`) with Add / Edit / Remove + editor;
    drives Switch Header/Source. PN-Qt hard-codes the lists in
    `MainWindow::switchHeader` (`src/app/MainWindow.cpp:1817`).
34. ✅ *Done (`src/app/FileAssociations`, `IntegrationPage`): Linux = desktop entry `pn-qt.desktop` + `xdg-mime default` (methods: Open / Offer in "Open With" only); Windows = HKCU\Software\Classes with Open / Edit / Edit with PN-Qt (written, not yet built or tried on Windows: check with M7). Startup check option + Check Now + `--checkassoc`.* **Integration — missing (info note only).** PN: Extension + Method (Open /
    Edit / Edit with PN) + list with conflict marker, "check associations on
    start", Check Now, "Add 'Edit With...' to Explorer", startup prompt dialog
    (`PN: pn.rc:1059-1087`); plus command line `--checkassoc`.
35. ✅ *Done: tools per project template (`<project projectid>` groups kept from PN's UserTools.xml), page with Edit Project Tools...* **Tools > Project Tools — missing page.** Per project-template tool lists
    (`PN: OptionsPages.cpp:699-720`).
36. ✅ *Done: the Tools page now is the tools editor (applied with OK); Tools > Add Tools... still opens it as a dialog.* **Tools — different.** PN edits tools directly on the page; PN-Qt opens a
    separate Tools dialog (all controls present).
37. ✅ *Done: current line and long line colors in Base Style Settings (see 28), "Blend highlight color" + alpha on Visual Help.* **Visual Help — partial.** Missing current-line color button, "Blend
    highlight color" + alpha slider, long-line color button (PN-Qt takes them
    from the theme) (`PN: pn.rc:871-883`).
38. ✅ *Done: Shift-JIS, GBK, Unified Hangul, Big5 (Johab only where Qt has it; the Ubuntu build does not).* **Defaults — partial.** Multi-byte character support for ANSI files has only
    "Default" (PN: Shift-JIS, GBK, Unified Hangul, Big5, Johab).
39. *Mini toolbar: done earlier. Command Bar: see 41. **Language: open** – PN-Qt has no translations yet; Qt's .ts/.qm machinery is ready (`tr()` everywhere). Which languages, and who translates? Until then the combo stays disabled.* **Interface — stubs.** Show Mini Editor Toolbar (see 1), Enable Command Bar
    (see 41), Language (English only).
40. ✅ *Done: "Auto-scroll caret position limits" heading with Horizontal / Vertical / Strictly enforce; "AutoComplete After: [n] characters" enabled by that radio (enable chains now cascade). **Kept on purpose:** Keyboard page as a tree by menu (PN: flat Group | Command list) – the tree has the same columns plus search; say if the flat list is wanted (could be a Classic or Modern switch).* **Layout differences (cosmetic):** Editing page puts "Auto-scroll caret
    position limits" in each label instead of a heading with indented rows and
    does not indent "Strictly enforce"; Autocomplete shows "Characters: [n]
    characters" and enables it from "autocomplete on" instead of the
    "AutoComplete After" radio; Keyboard page is a tree grouped by menu instead
    of PN's flat Group | Command list (Scintilla and Scripts groups of PN
    folded in).

## E. Menus and commands

41. ✅ *Done (decided 2026-12-04, `src/editor/CommandBar`, `MainWindow::runCommandLine`): a one-line bar at the bottom of each document window, above the mini toolbar as in PN. Alt+X (Tools > Command Mode) focuses it; Options > Interface > Enable Command Bar keeps it shown. Command names with completion (menu commands, tools, scripts; "Text (id)", the id or the menu text), `:42` / `:$`, `/regex` and `?regex`, `s/old/new/gi` and `%s/...` (selection or document), `w`, `q`, `wq`/`x`, `e file`; Up/Down history, Esc back to the text.* **Command Mode (Alt+X) and Command Bar — stub** (`MainWindow.cpp:783`;
    PN: 22 px command box above the mini toolbar, `childfrm.cpp:512-530`).
42. ✅ *Done in English (decided 2026-12-04, `src/help`, `docs/help`, how to write: `docs/help/README.md`).* Markdown help in `docs/help/en/{guides,menus,dialogs,panes,windows,options}` (about 70 pages: every menu command, option, dialog and pane, 10 guides), compiled in and published to the GitHub wiki by `.github/workflows/help-wiki.yml` (the wiki must be created once by hand). Every page opens with a short introduction, then (for menus and dialogs, except Find and Replace and About) a screenshot, then one paragraph per group of commands or controls. Screenshots are regenerated with `PNQT_HELP_SHOTS=docs/help/en/images tst_help screenshots`, using demo data only; the run fails if anything personal is visible. F1 everywhere, Help button in every dialog, ? on every pane, MCP help_search/help_page/help_for_ui. An id may have entries on two pages (a command and the option of the same name); F1 picks the page that fits where you are. `tst_help` checks complete coverage, ids, links, images, length, no TODO. **Next:** German help after the UI is translated (written with the German app, German screenshots); Italian, Spanish, French, maybe Chinese later. **Questions found while writing, answered 2026-12-04 and done:** (a) everywhere "UTF-8" and "UTF-8 with BOM" (ids stay `file.encoding.utf8NoMark` / `file.encoding.utf8`); (b) a new encoding marks the document modified; (c) About is "About PN-Qt"; (d) the File Changed question mentions losing changes only when there are unsaved ones; (e) Delete Project removed (we don't delete projects from disk); (f) `\xHH` and `\x{HHHH}` work in regex replacements.
43. ✅ *Done: lists the open projects (saved documents only).* **Editor context menu "Add to Project" submenu — missing**
    (`PN: textview.cpp:740-758`).
44. ✅ *Done: Open URL is grayed out without a URL at the caret (tooltip says why); Classic or Modern > "leave out Open URL" removes it like PN. Use As Script stays always enabled: in PN-Qt it saves the document as a script (no per-scheme script engines as in PyPN).* **Editor context menu "Open URL" — different:** PN removes it when there is
    no URL; PN-Qt always shows it. "Use As Script" is always enabled in PN-Qt
    (PN: only when the scheme has scripts).
45. ✅ *Done: the Find button has a drop-down "Search the Web (Google)" (find box text, else the word at the caret). Google Groups left out (search is gone).* **Find toolbar button drop-down (Google / Google Groups) — missing**
    (`PN: pn.rc:426-433, include/toolbar.h:267-283`).
46. *Open – Windows only, for M7* (needs the Windows shell context menu API; elsewhere Open Containing Folder / Open in Default Program exist). **Explorer shell submenus — missing** in Projects (file), Open Files and
    File Browser context menus (Windows shell menu; could be a Windows-only
    feature, elsewhere Open Containing Folder already exists).
47. *Kept on purpose:* the output is read-only in PN-Qt (tool output is not changed by accident); Copy and Clear exist. Say if an editable output is wanted (could be a Classic or Modern switch). **Output pane context menu "Cut" — missing** (our output is read-only).
48. ✅ *Done: the View entry is called "Change Scheme"; Classic or Modern > "List the schemes flat" gives PN's flat lists (default: by letter).* **New / View > Schemes menus — different:** PN lists schemes flat; PN-Qt
    groups them by letter. PN's View entry is called "Change Scheme".
49. ✅ *Done: Classic or Modern > "Hide Recent Projects while the list is empty" (default: shown grayed out with the reason).* **File > Recent Projects** shown always; PN only when the list is not empty.
50. ✅ *Done: Ctrl+NumPad+ / Ctrl+NumPad− as well as the standard keys.* **Zoom shortcuts — different:** PN Ctrl+NumPad+ / Ctrl+NumPad−; PN-Qt uses
    the standard ZoomIn/ZoomOut keys (keypad via Scintilla's own map, untested).
51. *Kept on purpose.* **Extensions menu — dropped on purpose** (no plugins).

## F. Panes and window behavior

52. ✅ *Done: the active view splits again in a nested splitter; Close View folds empty splitters away; sessions keep the split tree (`splitLayout`).* **Split views — partial.** PN splits can nest without limit; PN-Qt allows
    one split per window (`src/editor/EditorChild.cpp:940-970`).
53. ✅ *Done: Output + Find Results tabbed at the bottom, Tags left (tabbed with Clips/Projects), Scripts right; only for panes the saved layout does not know yet.* **Default dock layout — different.** PN: Find Results and Output tabbed
    together at the bottom; Text Clips, Projects, Tags, Browser tabbed left;
    Scripts and Open Files tabbed right. PN-Qt: Find Results and Output not
    tabbed; Scripts left, Tags right.
54. ✅ *Done as a Classic or Modern switch (`classic.tagsAllFiles`, default: active document only); a click jumps into that file.* **Tags pane — different.** PN shows one root per open saved file (kinds
    below); PN-Qt shows the active document only.
55. ✅ *Done as a Classic or Modern switch (`classic.clipsToolbarBottom`, default: beside the combo).* **Text Clips pane — different.** PN's toolbar is at the bottom; ours at the
    top beside the combo.
56. ✅ *Done: the note ("Passed the end of the document", "Not found") shows at the right of the bar, and the status bar keeps it too.* **Quick Find bar — different.** The "reached the starting point" note goes
    to the status bar instead of a label in the bar.

## G. Command line

57. ✅ *`--checkassoc` done (with 34).* `--checkassoc` missing (needs Integration, see 34). `--cleancschemes`,
    `--safemode`, `--findexts`, `--upgrade` not applicable (no compiled schemes,
    no extensions).

## H. Later: bigger extensions (PN-Qt additions, not PN parity)

58. **Show Me How: perform mode inside dialogs + AI pointer.** Today perform
    mode only opens menus, runs commands and opens Options at a setting; steps
    inside a dialog are only highlighted (so e.g. "remove the shortcut of
    Arrange Naturally" cannot be performed). Plan (about one day, medium):
    - Perform widget steps: click buttons, type into text fields letter by
      letter (step field `text`), select a list/tree entry (`item`), enter a
      key sequence (`keys`). Steps wait until a dialog/page has appeared.
    - Targets for single list/tree entries (ring around the entry, not the
      whole tree) and object names for the Options OK/Cancel buttons.
    - AI pointer: a big half-transparent arrow with a bot badge, drawn by us
      (the real mouse is never moved: impossible on Wayland, and it would take
      the user's mouse). It glides between controls; a click shows a press and
      a ripple ring. Dialogs and menus are separate windows and we may only
      draw inside our own windows, so between windows the pointer reappears
      instead of gliding.
    - How the assistant knows what to click: it never uses coordinates, only
      ids; the app looks the widget up at each step. `list_ui_elements` should
      also list dialog controls (object name, label, tooltip), and common
      tasks get targets with built-in routes, like `setting:` already has:
      e.g. `keyboard:window.arrangeNaturally` with action add/remove expands
      to Options → search → select → Remove/Add → OK. Later: toolbar items,
      styles.

59. ✅ **"File Changed" question: a Compare button.** Done: Compare opens the Diff Result window (disk vs. text) and the question comes back at the next check of the window. When another program
    changed an open file, the question (dialog.fileChanged, EditorChild::
    checkDiskChanges) offers only Yes/No. Add **Compare**: it opens the Diff
    Result window with the text in PN-Qt against the file on disk (like
    *Tools → Compare with Saved Version*); the question then comes back, or
    the diff window offers Reload / Keep Mine. Small: the diff exists, the
    session restore already asks Compare / Keep Mine / Load Disk Version.

60. **New languages through an AI assistant: MCP tools for schemes.** Instead
    of PN's user-defined languages (see "Not counted"), an assistant writes a
    TOML scheme on top of the Lexilla lexer of a similar language. Possible
    today with full control (`get_editor_info` gives the config folder,
    `new_document` + `set_text` + `save_document` put the file into
    `<config>/schemes`, where it is loaded at once; `open_file` with the new
    language shows the result), but the assistant works half blind. Add
    (about half a day, small):
    - `get_scheme` (read only): the TOML of any scheme, built-in ones
      included (they are compiled into the program, so an assistant
      connected only through MCP cannot read them as a starting point).
    - `list_lexers` (read only): Lexilla's own description of each lexer:
      style numbers and names, keyword lists, properties (`NameOfStyle`,
      `DescribeWordListSets`, `PropertyNames`), so no style number is
      guessed.
    - Scheme errors reported back (unknown lexer, style number, keyword
      list or property, as `tst_schemes` checks for the built-in ones), in
      the reply of a check tool or of `list_languages`; check what the user
      sees today.
    - A short help entry: "a new language with an AI assistant".

---

## Not counted (intentional, documented in CLAUDE.md)
Extensions/plugins and PyPN (replaced by the script hook and MCP); Windows
registry settings (files instead); File Browser uses our own tree instead of
the Windows shell tree.

User-defined languages (PN: `schemes/user/*.schemedef` and the generic lexer
`customscheme/schemelexer.cpp`, added to this list on 2026-12-13): most
probably not built, and `.schemedef` files are not imported. Lexilla has
lexers for far more languages than Scintilla had then (PowerShell, one of
PN's two examples, has its own lexer now). For a language without one, a
TOML scheme takes the lexer of a similar language with its own keywords,
comments and colors; an AI assistant can write that file from an existing
scheme.
