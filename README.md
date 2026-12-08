# PN-Qt The Cute Programmer's Notepad

**A cross-platform rewrite of [Programmer's Notepad](https://github.com/simonsteele/pn) for Linux and Windows.**

Programmer's Notepad 2.4 is a fast Windows-only editor built on Win32/WTL. It has not been developed since 2017. PN-Qt keeps PN's UI and feature set: the same menus, toolbars, shortcuts, docking panes and options tree. Under the hood it uses Qt 6 and current Scintilla/Lexilla, and it adds a few features PN never had.

**Why MDI?** A multiple-document interface (MDI) is still one of the most powerful ways to work with many files at once, for people who know how to use it: windows next to each other, overlapping, tiled or cascaded, each with its own size and split. Yet the choice of MDI editors has been getting smaller and smaller, and on Linux there is hardly one left. PN-Qt is a small attempt to offer that alternative again. And if you prefer tabs, maximize a window and use it as a tabbed editor.

> **Status:** [0.1.0 pre-release](https://github.com/ldornbusch/pnqt/releases) with downloads for Linux (AppImage, .deb) and Windows (zip). See [`docs/development.md`](docs/development.md) for building and the roadmap.

| Light mode | Night mode |
|---|---|
| ![PN-Qt in light mode: MainWindow.cpp, CMakeLists.txt with its minimap and a build log tiled, with an ancient legend floating semi-transparently above them](docs/images/screenshot-light.png) | ![PN-Qt in night mode: the same windows with dark editor and window chrome](docs/images/screenshot-night.png) |

*PN-Qt editing its own source: C++ on the left, CMake (with the minimap) and the build log on the right, and an ancient legend floating see-through above them, because real MDI windows can overlap. Night mode switches the editor colours and the window chrome.*

---

## Why

- **Linux lacks a modern MDI editor**, and PN-Qt brings one back.
- **PN users moving to Linux** find every menu item, dialog and option where they expect it.
- **Works with AI tools**: a built-in MCP server lets an AI assistant read and edit your documents, and shows you what it changed.
- **Fast**: it starts in a fraction of a second, even with a full session.

## Features

### Programmer's Notepad, brought into the 2020s
Everything PN 2.4 had is still there, in the same place: the menus, toolbars, shortcuts, docking panes, the options tree, projects (`.pnproj`), text clips, tools and the Output pane. It is still a small, fast editor for people who read and write code all day: no plugins to install, no Electron, no account. What changed is under the hood: Qt 6 instead of Win32, current Scintilla and Lexilla with 54 languages, colours from shared light and dark themes, settings as plain files, and the same program on Linux and Windows.

### New
| Feature | Summary |
|---|---|
| **Replace in Files** | A fourth tab of the Find dialog. Preview every match in Find Results and tick the ones to replace; keeps each file's encoding and line endings, can write backups, and undoes the whole batch in one step. |
| **Compare and overlay** | *Tools → Compare Files…* shows two files (or windows, the saved version, the clipboard) side by side with changes highlighted. *Window → Overlay on* lays one window see-through over another, with changed lines coloured. |
| **Follow Mode** | *View → Follow File* shows a growing log file live, like `tail -f`, with pause, filter and highlight patterns. Changed lines light up and fade after a reload or an AI edit. |
| **Minimap** | An overview of the whole file at the right edge of each window; click or drag to scroll. |
| **MCP server** | Lets an AI assistant read, search and edit your documents as undoable steps, read only or with full control, and point at the real menus and buttons to show you how something is done. Off by default. See [`docs/mcp.md`](docs/mcp.md). |
| **Night mode** | Dark editor and window chrome, following the system or switched by hand. |
| **Improved MDI** | *Window → Arrange Naturally* sizes the windows by their content; windows can be made transparent; a background image or gradient fills the space behind them. |
| **Other modernizations** | TOML schemes, preferences quick search, session restore, Byte View, Focus Mode, "Show me how" help mode. |

## Documentation

- **Help**: the complete help in English and German, in the program (*Help → Contents*, or F1 on any menu item, dialog, option or pane) and in the [project wiki](https://github.com/ldornbusch/pnqt/wiki).
- [`docs/development.md`](docs/development.md): code layout, building, roadmap.
- [`docs/pn-qt-spec.md`](docs/pn-qt-spec.md): full design spec.
- [`CLAUDE.md`](CLAUDE.md): decisions, environment and working notes for AI-assisted development.
- [`docs/follow-mode.md`](docs/follow-mode.md), [`docs/hex-view.md`](docs/hex-view.md), [`docs/session-restore.md`](docs/session-restore.md): designs of Follow Mode, the Encoding View and session restore.
- [`docs/pn-ui-inventory.md`](docs/pn-ui-inventory.md): parity checklist covering every PN 2.4 menu, context menu, dialog and option.

For reference, menus and dialogs of the original PN are in `pnwtl/pn.rc` of [simonsteele/pn](https://github.com/simonsteele/pn).

## License

PN-Qt is under the BSD 3-Clause License ([`LICENSE`](LICENSE)), like the original Programmer's Notepad. It is an independent rewrite and is not affiliated with the original author.

The built-in schemes, colours and text clips are derived from Programmer's Notepad 2 by Simon Steele. PN-Qt contains Scintilla, Lexilla and toml++ and the Unicode character names, and uses Qt 6 under the LGPL 3. Their notices are in [`THIRD-PARTY-NOTICES.txt`](THIRD-PARTY-NOTICES.txt), in every package, and in the program under *Help → About → Licences*.
