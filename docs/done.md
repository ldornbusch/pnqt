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

See "Decisions already made" in CLAUDE.md for details: Follow Mode and fading reload (`docs/follow-mode.md`), Encoding View / Byte View (`docs/hex-view.md`), session restore and hot exit (`docs/session-restore.md`), minimap, window overlay, help and German translation, large files: no highlighting over 32 MB, refusal over 1 GB, lexing only what is shown (`docs/large-files.md`).

## Finished tasks (shortly before 0.1.0)

- **Navigate Back/Forward** (PN issue #211): history across windows, Alt+Left/Right and mouse buttons, Go to Last Edit; commands `nav.back`, `nav.forward`, `nav.lastEdit`. 8 Dec 2026.
- **Font and color changes apply at once**: `SchemeRegistry::reload()` (load + `reloaded()`), used where scheme/theme files are written. 7 Dec 2026.
- **"File Changed" question with Compare** (`docs/missing-features.md` #59): opens the Diff Result window, disk vs. text.

## Finished tasks (after 0.1.0)

(none yet)
