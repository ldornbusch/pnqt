# PN 2.4 UI Inventory (from pnwtl/pn.rc)

Source of truth for feature parity. Extracted from `pnwtl/pn.rc`, the `OptionsPage*.cpp` files and the window code (`childfrm.cpp`, `mainfrm.cpp`, `include/toolbar.h`, `controls/pntabcontrol.cpp`, `TabbingFramework/`).
What PN-Qt still lacks or does differently: `docs/missing-features.md` (audit of 2026-12-03).

## Main menu (document open, IDR_MDICHILD)
**File**: New (by scheme) · Open · Open Project(s) · Open Workspace · Revert · Save · Save As · Save All · Save Workspace As · Encoding (ANSI, UTF-8, UTF-16 BE, UTF-16 LE, UTF-8 No Mark) · Export (RTF, HTML) · Write protect · Properties · Close · Close Project(s) · Close All · Print · Print Setup · Recent files/projects · Exit

**Edit**: Undo · Redo · Cut · Copy · Copy as RTF · Paste · Clipboard Swap · Line (Cut, Copy, Delete, Duplicate, Transpose, Move Up, Move Down) · Selection (Compress Whitespace, Duplicate, Strip Trailing Blanks, Remove Blank Lines, Join Lines, Split Lines) · Lowercase · Uppercase · Select All · Comments (Line, Stream, Block, Uncomment) · Tabs→Spaces · Spaces→Tabs · Goto · Jump To · Autocomplete · Insert Text Clip (PN-Qt adds: Navigate Backward · Navigate Forward · Go to Last Edit)

**Search**: Find · Find Next · Find Next/Previous Current Word · Find Previous · Find in Files · Replace · Quick Find

**View**: Toolbar · Windows (Project, Text Clips, Find Results, Tags, Scripts, File Browser, Open Files, Current Editor) · Status Bar · Line End Markers · Line Numbers · Mark Whitespace · Syntax Highlighting · Word Wrap · Bookmarks (Toggle, Next, Previous, Clear) · Zoom In/Out · Folding (Toggle, Collapse All, Expand All) · Schemes (change scheme) · Individual Output · Output

**Tools**: Line Endings (CRLF, LF, CR, Convert Automatically) · Use Tabs · user tools (per scheme) · Add Tools · Stop Tools · Record Script · Stop Recording · Command Mode · Customize Toolbar · Options

**Window**: Cascade · Tile Horizontal · Tile Vertical · Arrange Icons · *(PN-Qt: Arrange Naturally)* · Split Horizontal · Split Vertical · Close View · Close All Other Windows · window list

**Help**: Contents · Home Page · GitHub · Online Help · Check for Updates · Report a Bug · About

## Context menus
Editor (incl. dynamic "Add to Project" submenu, Open URL only when a URL is selected) · Output pane (Cut, Copy, Word Wrap, Clear, Hide) · Tags (ctags) · Regex helper: find (incl. Not) / replace (tagged expressions 1–9) · Find bar dropdown (Google, Google Groups) · Project file (+ Explorer shell submenu) / folder / magic folder / project / workspace · Remove project · Tabs · Open Files (tab menu + Explorer submenu) · File browser (shell menu + Refresh) · Text clips · Print header/footer fields (%f %d %D %T %c %t %u %p %P)

## Dialogs
About · Input box · Options · Tool editor (+ console I/O page) · SmartStart editor · Alternate-file editor · File type editor · Text clip editor (Scintilla) · Page setup (header/footer) · Print · File properties (editable: scheme, line endings, encoding, tab width; shows lines/chars/words) · Jump To (Tag / Parent / Line) · Find/Replace/Find in Files (FindEx) · New Project (template icon list) · Project properties · Magic Folder wizard (2 pages) · File association info
- Open dialog with Encoding combo (Automatic, UTF-8, UTF-16 BE, UTF-16 LE, UTF-8 No BOM) · Save As with File Format combo (No change, CR+LF, LF, CR)
- Save Modified Items (checklist of modified documents and projects, Yes/No/Cancel) on Close All / Close Others / Exit
- File Changed (on disk; reload? + "do not check this file again"), checked when the app is activated · Encoding conversion confirmation · Save failed on write-protected file (Save As / Overwrite)

## Main window
- **Toolbar**: New, Open | Save, Save All | Close | Undo, Redo | Cut, Copy, Paste | Scheme combo | Find in Files, find combo, Find (drop-down: Google, Google Groups). Customizable (add/remove/reorder, saved); extra buttons: New Project, New Project Group, Zoom In/Out, Record/Stop Recording, Revert, the six editor toggles.
- **Quick Find bar**: close, text (red when not found), Find Next, Find Previous, Match case, "reached the starting point" label.
- **Status bar**: `[line:col] : lineCount` · Modified · encoding · line endings · INS/OVR · message pane (menu help, selection length / rectangular selection, MRU path on hover). Double-click position → Go To; double-click INS → toggle overtype.
- **MDI area**: double-click on empty area → Open (or New). Esc in the editor hides per-window output, then Output, then Find Results. F6 / Shift+F6 next / previous pane.
- **Tab strip**: fixed `[◄][►][×]` at the right end (scroll left/right always shown, × closes the active tab, tooltips); selected tab bold; read-only icon; " *" when modified; middle-click closes; double-click tab closes; double-click empty strip → new document; drag to reorder; context menu.
- **Default dock layout**: bottom: Find Results + Output tabbed; left: Text Clips, Projects, Tags, Browser tabbed; right: Scripts, Open Files tabbed.

## Document window
- **Mini editor toolbar** (on by default): flat strip at the bottom of each document window, six check buttons synced with the View menu: Syntax highlighting, Word wrap, Line numbers, Visible whitespace, Visible line endings, Write protect.
- **Command bar** (optional, off): text box above the mini toolbar (Command Mode, Alt+X).
- **Split views**: split the focused view, nesting without limit; Close View.
- **Individual output**: output split inside the window.

## Panes
- Tags: one root per open saved file, kinds below. Text Clips: scheme combo, tree, 5-button toolbar at the bottom. Open Files: list with state icons. Projects: tree with label editing and drag/drop.

## Command line
`--reset` · `--cleancschemes` · `--checkassoc` · `--allowmulti` · `--exit` · `--safemode` · `--findexts` · `--upgrade` · per file `-l/--line`, `-c/--col`, `-s/--scheme`, `--readonly` · `.pnproj`/`.ppg` open as projects

## Scheme files
- `schemes/*.scheme` (XML): one per language on top of a Scintilla lexer; PN-Qt imports them with `pnqt --import-scheme <file>` (into TOML).
- `schemes/user/*.schemedef` (XML), **user-defined languages**: a language Scintilla has no lexer for, described without code (up to 5 keyword lists, 2 string types, a line comment and 3 block comment types, identifier and number character classes, a preprocessor prefix, case sensitivity, braces for folding) and colored by PN's generic lexer (`customscheme/schemelexer.cpp`). Examples shipped: PowerShell, LSL. Not in PN-Qt (see `docs/missing-features.md`, "Not counted").

## Options dialog — tree and settings
**General**
- *General*: allow multiple instances · maximize new windows · show full path · start with blank document · tab order by recent use · remember open files/projects · check for updates · testing releases · backup files on save · allow editing read-only · MRU size (1–50) · tabs: show, only when maximized, at bottom
- *Interface* (dialogs): open dialog starts in current file's dir · find dialog hide / semi-transparent · mini editor toolbar · language · command bar
- *Confirmations*: on re-open file (Re-Open / Ask / Switch) · on dropped open file (Re-Open / Ask / Switch)
- *Keyboard*: command list · current shortcuts · assign / add / remove

**Editor**
- *Defaults*: line numbers · word wrap · use tabs · tab width · line endings · encoding · visible line endings · visible whitespace · multi-byte support for ANSI
- *Editing*: strict auto-scroll · block caret · multiple selections · typing into multiple carets · virtual space · auto-scroll limits (horizontal px, vertical lines)
- *Visual Help*: indentation guides · folding · highlight all instances of selected word · highlight current line + color/blend · long-line help (none / line at edge / highlight beyond) + column · line padding top/bottom
- *AutoComplete*: enable · scheme keywords · tags · only when asked · after N characters · auto-close HTML/XML tags

**Fonts and Colors**
- *Base style settings*: font, size, colors, bold/italic/underline · selection fg/bg · cursor · indentation guides · selected-word highlight · mark-all highlight · template field
- *Styles* (style classes): per class font/size/colors/bold/italic/underline/fill to EOL · preview · presets load/save
- *Advanced* (schemes): per scheme → Styles tab (font, size, colors, fill EOL, reset/reset all) · Keywords tab (edit, sort, reset) · Misc tab (selection/cursor/indent-guide colors, indentation override: tabs/spaces)

**Files**
- *New Files*: default scheme · SmartStart (enable + rules)
- *File Types*: extension → scheme mapping · strip trailing spaces on save · ensure final newline
- *Alternate Files*: pairs (e.g. .c ↔ .h)
- *File Associations*: extension/method list · check on start · check now (Windows only)

**Tools**: per-scheme tools list (add/edit/remove/reorder, first = default) · Project tools

**Extensions**: installed extensions (Name | Version | Enabled) · link to more

(PN tree: General > Defaults, Editing, Visual Help, Confirmations, Interface, Keyboard, Autocomplete · Fonts and Colors > Styles, Advanced · Files > New Files, Alternate Files · Integration · Tools > Project Tools · Extensions. The Code Templates page exists in PN's source but is never added to the dialog.)
