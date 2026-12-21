# PN-Qt: done

What is built, with where to find it. Newest finished tasks at the end.

## Milestones (before 0.1.0)

1. CMake skeleton, main window, MDI, open/save, Scintilla + Lexilla, TOML schemes, night mode.  ✅ done
2. PN menus/toolbars/shortcuts, find/replace, recent files, Window menu.  ✅ done
3. Docks: output + tools, find in files, replace in files, text clips, projects; Diff Result window; minimap; window overlay.  ✅ done (open: minimap markers)
4. Settings registry, preferences dialog with quick search, keyboard mapping, PN .scheme importer.  ✅ done (open: style presets)
5. MCP server: documents, editing, search/replace, diff, commands, projects, settings.  ✅ done (`src/mcp`, `docs/mcp.md`): Read only / Full control, ask-before-changes
6. Guidance overlay ("show me how").  ✅ done (`src/guidance`, Help > Show Me How..., MCP highlight_ui/show_steps)
7. Packaging: AppImage/.deb, Windows installer/zip.  ✅ done: **0.1.0 published on 12 Dec 2026** (tag `v0.1.0`). `.github/workflows/build.yml` builds the AppImage, the .deb, the .rpm (Fedora), the Arch package (`packaging/arch/PKGBUILD`), the Windows zip and the Windows installer (Inno Setup, `packaging/windows/pnqt.iss`; MSVC on the runner), tries each package once, adds build attestations (`gh attestation verify <file> --repo ldornbusch/pnqt`), and on a tag `v<version>` puts them with checksums into a draft release. Actions are pinned to commits, downloaded tools to checksums, Chocolatey packages to versions, the Fedora/Arch images to digests. The workflow runs when started by hand, for pull requests and for a version tag, not on every push. The license notices (`THIRD-PARTY-NOTICES.txt`, `licenses/`) must be in every package. Release steps (test the packages, tag, VirusTotal scan of the Windows files, publish the draft by hand): `docs/development.md`, "Making a release".

## Features beyond the milestones (before 0.1.0)

Details moved here from CLAUDE.md (they no longer steer new work):

- **Night mode**: dark editor theme + dark Qt palette; follow OS or manual toggle.
- **Replace in Files**: new (PN only has Find in Files). Fourth tab in the Find dialog, preview in Find Results with per-match ticks, keeps encoding/line endings, backups, undo of the whole batch, background thread.
- **Diff** (files only, mainly so the AI can show its changes): compare two files (or open windows, file vs saved, vs clipboard) in a Diff Result MDI window: side-by-side with synced scrolling, changed lines + inline changes highlighted, next/prev change, copy change left/right, ignore whitespace/case, export unified diff. Also from Find Results/Projects context menus and via MCP.
- **Window overlay** (new, visual diff, part of the M3 diffing work): Window → Overlay on lays this window transparently over another one, same geometry/zoom/scrolling; LineDiff aligns the rows with spacer annotations so changed lines stay on the same row; green = only in your (primary) file, red = only in the other, changed rows blend to yellow/orange. Overlay toolbar: transparency slider, swap, previous/next difference (F7 / Shift+F7), diff colors on/off, stop (moves the windows apart). Selections are hidden during the overlay and restored afterwards. Code: `src/features/OverlaySession`, `src/features/LineDiff`.
- **Minimap** (new): right-edge overview per editor, a picture (`src/editor/Minimap`): one small block per character in the color of its style, made again only when text, styles or scroll position change, so repaints are one image copy (not a second Scintilla view: that was slow to repaint); shaded viewport, click/drag to scroll. View → Minimap per window (like Line Numbers), the option is the default for new windows; off by default.
- **Follow Mode** (new, `docs/follow-mode.md`): changed lines light up and fade (`src/editor/Fade`, Options > Visual Help > Change Highlights; reloads, followed files and AI edits); a reload changes only the lines that differ (one undo step); View > Follow File = live `tail -f` view (read-only, rotation/truncation separators, `src/features/Follow`), Log File scheme with our own lexer (`src/schemes/lexers/LexLog.cpp`), filter and highlight patterns in the follow bar; MCP `follow_file`, `get_new_lines`, `highlight_changes`.
- **Encoding View** (new, `docs/hex-view.md`): View > Byte View below the text, linked caret/selection, the bytes in the file's encoding with the BOM (`src/editor/ByteView`, `Bytes::Map`); overwrite only, never insert/delete bytes; character info (status bar, Unicode names from `data/unicode/names.z`, `src/editor/CharInfo`), Options > Visual Help > Mark characters; Tools > Fix Characters and File > Encoding > Reinterpret As (`src/features/EncodingFixes`); files that are not text open as bytes, write protected; invalid UTF-8 bytes are kept, never silently replaced. MCP `read_bytes`, `char_info`, `find_suspicious_characters`, `show_bytes`, `fix_characters`, `reinterpret_encoding`.
- **Session restore / hot exit** (new, `docs/session-restore.md`): quitting stores all windows, layout and unsaved buffers and restores them on start; periodic autosave and crash recovery; named sessions.
- **License**: BSD-3-Clause, like PN (`LICENSE`).
- **Large files**: no highlighting over 32 MB, a clear refusal over 1 GB, lexing only what is shown (`docs/large-files.md`).
- **Help and German translation**: see "Help" and "Translations" in CLAUDE.md.

## Finished tasks (shortly before 0.1.0)

- **Navigate Backward / Forward** (new, PN issue #211, `src/features/NavHistory`): a history of caret jumps across all document windows, like Visual Studio. Nothing is recorded at the jump sites: MainWindow compares the caret with where it was at Scintilla's last update, so every jump (Goto, Find, Find Results, bookmarks, Ctrl+End, Page Down, window switches) is caught in one place; positions within 5 lines merge, places only passed through (held Page Down) are replaced, edited places are kept, positions move with the text, closed windows drop out. `nav.back` (Alt+Left), `nav.forward` (Alt+Right), mouse back/forward buttons, `nav.lastEdit` (Ctrl+Shift+Q). In a Diff window Alt+Left/Right copy changes, so the two commands are disabled there. 8 Dec 2026.
- **Font and color changes apply at once**: `SchemeRegistry::reload()` (load + `reloaded()`), used where scheme/theme files are written. 7 Dec 2026.
- **"File Changed" question with Compare** (`docs/missing-features.md` #59): opens the Diff Result window, disk vs. text.

## Finished tasks (after 0.1.0)

(none yet)
