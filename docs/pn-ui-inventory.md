# PN 2.4 UI Inventory (from pnwtl/pn.rc)

Source of truth for feature parity. Extracted from `pnwtl/pn.rc` and the `OptionsPage*.cpp` files.

## Main menu (document open, IDR_MDICHILD)
**File**: New (by scheme) · Open · Open Project(s) · Open Workspace · Revert · Save · Save As · Save All · Save Workspace As · Encoding (ANSI, UTF-8, UTF-16 BE, UTF-16 LE, UTF-8 No Mark) · Export (RTF, HTML) · Write protect · Properties · Close · Close Project(s) · Close All · Print · Print Setup · Recent files/projects · Exit

**Edit**: Undo · Redo · Cut · Copy · Copy as RTF · Paste · Clipboard Swap · Line (Cut, Copy, Delete, Duplicate, Transpose, Move Up, Move Down) · Selection (Compress Whitespace, Duplicate, Strip Trailing Blanks, Remove Blank Lines, Join Lines, Split Lines) · Lowercase · Uppercase · Select All · Comments (Line, Stream, Block, Uncomment) · Tabs→Spaces · Spaces→Tabs · Goto · Jump To · Autocomplete · Insert Text Clip

**Search**: Find · Find Next · Find Next/Previous Current Word · Find Previous · Find in Files · Replace · Quick Find

**View**: Toolbar · Windows (Project, Text Clips, Find Results, Tags, Scripts, File Browser, Open Files, Current Editor) · Status Bar · Line End Markers · Line Numbers · Mark Whitespace · Syntax Highlighting · Word Wrap · Bookmarks (Toggle, Next, Previous, Clear) · Zoom In/Out · Folding (Toggle, Collapse All, Expand All) · Schemes (change scheme) · Individual Output · Output

**Tools**: Line Endings (CRLF, LF, CR, Convert Automatically) · Use Tabs · user tools (per scheme) · Add Tools · Stop Tools · Record Script · Stop Recording · Command Mode · Customize Toolbar · Options

**Window**: Cascade · Tile Horizontal · Tile Vertical · Arrange Icons · *(PN-Qt: Arrange Naturally)* · Split Horizontal · Split Vertical · Close View · Close All Other Windows · window list

**Help**: Contents · Home Page · GitHub · Online Help · Check for Updates · Report a Bug · About

## Context menus
Editor · Output pane · Tags (ctags) · Regex helper (find/replace) · Find bar dropdown · Project file / folder / magic folder / project / workspace · Remove project · Tabs · File browser · Text clips · Print header/footer fields

## Dialogs
About · Input box · Options · Tool editor (+ console I/O page) · SmartStart editor · Alternate-file editor · File type editor · Text clip editor · Page setup (header/footer) · File properties · Jump To · Find/Replace/Find in Files (FindEx) · New Project · Project properties · Magic Folder wizard (2 pages) · File association info

## Options dialog — tree and settings
**General**
- *General*: allow multiple instances · maximize new windows · show full path · start with blank document · tab order by recent use · remember open files/projects · check for updates · testing releases · backup files on save · allow editing read-only · MRU size (1–50) · tabs: show, only when maximized, at bottom
- *Interface* (dialogs): open dialog starts in current file's dir · find dialog hide / semi-transparent · mini editor toolbar · language · command bar
- *Confirmations*: on re-open file (Re-Open / Ask / Switch) · on dropped open file (Re-Open / Ask / Switch)
- *Keyboard*: command list · current shortcuts · assign / add / remove
- *Advanced* (extensions list)

**Editor**
- *Defaults*: line numbers · word wrap · use tabs · tab width · line endings · encoding · visible line endings · visible whitespace · multi-byte support for ANSI
- *Editing*: strict auto-scroll · block caret · multiple selections · typing into multiple carets · virtual space · auto-scroll limits (horizontal px, vertical lines)
- *Visual Help*: indentation guides · folding · highlight all instances of selected word · highlight current line + colour/blend · long-line help (none / line at edge / highlight beyond) + column · line padding top/bottom
- *AutoComplete*: enable · scheme keywords · tags · only when asked · after N characters · auto-close HTML/XML tags

**Styles**
- *Global styles*: font, size, colours, bold/italic/underline · selection fg/bg · cursor · indentation guides · selected-word highlight · mark-all highlight · template field
- *Style classes*: per class font/colours/fill to EOL · presets load/save
- *Schemes*: per scheme → Styles tab (font, size, colours, fill EOL, reset/reset all) · Keywords tab (edit, sort, reset) · Misc tab (selection/cursor/indent-guide colours, indentation override: tabs/spaces)

**Files**
- *New Files*: default scheme · SmartStart (enable + rules)
- *File Types*: extension → scheme mapping · strip trailing spaces on save · ensure final newline
- *Alternate Files*: pairs (e.g. .c ↔ .h)
- *File Associations*: extension/method list · check on start · check now (Windows only)

**Tools**: per-scheme tools list (add/edit/remove/reorder, first = default) · Project tools

**Text Clips / Code Templates**: per-scheme keyword clips (add/edit/remove)

**Extensions**: installed extensions
