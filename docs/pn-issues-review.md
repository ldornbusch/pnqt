# PN issues review (simonsteele/pn, open issues) vs PN-Qt

State checked against ldornbusch/pnqt on 2026-12-07 (git history, docs/development.md, docs/missing-features.md, source). Bugs and issues tied only to the old Windows build are left out.

Status: **Done** = in PN-Qt · **Partly** = part of it exists · **Open** = not built · **Task** = planned in CLAUDE.md, not built.
Effort = remaining work.

| Issue | Topic | Status | Effort | Verdict |
|---|---|---|---|---|
| #202 | Dark theme | Done (night mode) | – | Done |
| #199, #196, #148, #127, #154, #161, #98 | Markdown, JSON, Go, JS template strings, CSS/JS in HTML/PHP, PowerShell comments | Done (Lexilla, 53 schemes) | very low | Check each with a test file |
| #28, #177, #80 | Shared colors, custom syntax, style inheritance | Done (TOML schemes, themes, per-language colors) | – | Done |
| #210 | Remove BOM | Done (Fix Characters) | – | Done |
| #204 | Hex view of text | Done (Byte View) | – | Done |
| #100, #147 | Recover unsaved work after a crash | Done (session restore, autosave) | – | Done |
| #23, #115, #52 | Window positions, save project on exit, last project | Done (session restore) | very low | Check that projects are restored |
| #94 | Auto-reload unchanged files | Done (option + fading reload) | – | Done |
| #159 | Cancel Find in Files | Done | – | Done |
| #14, #119 | High DPI | Done (Qt) | – | Done |
| #166, #171 | 64-bit | Done (win64 CI) | – | Done |
| #165 | Case change in regex replace (\U, \L) | Done | – | Done |
| #191 | Word completion from the document | Done (AutoComplete document words) | – | Done |
| #190 | Print without dark background | Done (color on white) | – | Done |
| #8 | Goto Line centers the line | Done | – | Done |
| #51 | Click margin to set bookmark | Done | – | Done |
| #139 | Matching-bracket highlight | Done | – | Done |
| #195 | Default font size | Done (Styles page) | – | Done |
| #106 | Copy / bookmark Find Results | Partly (copy done) | low | Do: bookmarks from results |
| #141 | Rename file | Partly (Projects pane only) | very low | Do: File > Rename for any open file |
| #140 | Middle-click to close | Partly (tab strip only) | very low | Do: also in Open Files |
| #7 | Drag a window onto a project | Partly (Projects pane accepts drops; tabs/windows unclear) | low | Check, then do |
| #211 | Back/Forward navigation | Done (Edit > Navigate Backward / Forward, Go to Last Edit) | low | Done |
| #131, #162, #164, #104 | Parameter hints, API files, D autocomplete | Task (LSP) | high | Do, after design/lsp.md |
| #24 | Quick Open | Open | medium | Do |
| #178 | Favorites menu | Open | low | Do |
| #84 | Save files that need admin rights (pkexec) | Open | medium | Do |
| #105, #134 | Large files | Open | high | Do, after 0.1.0; design draft in `docs/large-files.md`. In two parts. **Files that are not text** open in the Byte View only, from a memory map of the file: nothing is copied, the system reads only the pages on screen, the scroll bar comes from the file size, overwritten bytes are kept in a small list until Save; no Scintilla document behind it, so any size opens at once. **Huge text files** (logs of several GB): a large-file mode that shows a window of the file, design first. |
| #128 | Several marks in different colors | Open | low | Do |
| #194 | Clearer current-match highlight | Open (check) | very low | Do |
| #176 | Font ligatures | Done (Qt shapes text; no on/off switch on purpose: pick a font without ligatures) | – | Done |
| #109 | Type input into a running tool | Open (stdin only) | medium | Do |
| #95 | Tool output encoding | Open | very low | Do |
| #156 | Ctrl+PgUp/PgDn to switch windows | Open | very low | Do |
| #111 | Highlight active file in project tree | Open | low | Do |
| #197 | Pilcrow as line-ending marker | Open | low | Do |
| #123 | Find several words in any order | – | medium | Don't: rare; regex lookahead does it |
| #193 | Delphi-style Smart Tab | – | low | Don't: rare; indent settings cover it |
| #4 | Write-protect a whole project | – | low | Don't: rare; file permissions do it |
| #89 | Remote editing over FTP/SFTP | – | very high | Don't: one-tool rule; use sshfs / GVFS / KIO |