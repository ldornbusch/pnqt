# PN-Qt, the Cute Programmer's Notepad

**A cross-platform rewrite of [Programmer's Notepad](https://github.com/simonsteele/pn) for Linux and Windows.**

Programmer's Notepad 2.4 is a fast Windows-only editor built on Win32/WTL. It has not been developed since 2017. PN-Qt keeps PN's UI and feature set: the same menus, toolbars, shortcuts, docking panes and options tree. Under the hood it uses Qt 6 and current Scintilla/Lexilla, and it adds a few features PN never had.

**Why MDI?** A multiple-document interface (MDI) is still one of the most powerful ways to work with many files at once, for people who know how to use it: windows next to each other, overlapping, tiled or cascaded, each with its own size and split. Yet the choice of MDI editors has been getting smaller and smaller, and on Linux there is hardly one left. PN-Qt is a small attempt to offer that alternative again. And if you prefer tabs, maximize a window and use it as a tabbed editor.

> **Status:** 0.1.0 is the first public version: usable every day, but young. Downloads for Linux and Windows are on the [releases page](https://github.com/ldornbusch/pnqt/releases); see [Install](#install) and [Known limits](#known-limits).

| Light mode | Night mode |
|---|---|
| ![PN-Qt in light mode: MainWindowCommands.cpp and CMakeLists.txt with their minimaps and a test log tiled, with an ancient legend floating semi-transparently above them](docs/images/screenshot-light.png) | ![PN-Qt in night mode: the same windows with dark editor and window chrome](docs/images/screenshot-night.png) |

*PN-Qt editing its own source: C++ on the left and CMake top right (both with the minimap), the test log below it, and an ancient legend floating see-through above them, because real MDI windows can overlap. Night mode switches the editor colors and the window chrome.*

---

## Install

Take the file for your system from the [releases page](https://github.com/ldornbusch/pnqt/releases). `SHA256SUMS.txt` there holds the checksums of all files. Each file also has a build attestation from GitHub: `gh attestation verify <file> --repo ldornbusch/pnqt` shows that it was built by this repository's workflow and from which commit.

| System | File | How |
|---|---|---|
| Windows 10 or 11 (64 bit) | `pnqt-<version>-windows-x64-setup.exe` | The installer: for your user only (no administrator rights), with a Start menu entry and an uninstaller. Neither it nor the program is signed, so Windows may show a "Windows protected your PC" warning the first time: choose *More info → Run anyway*. On Windows 11 with *Smart App Control* switched on, unsigned programs are blocked without that choice; PN-Qt then runs only with Smart App Control switched off (*Windows Security → App & browser control*). |
| Windows, without installing | `pnqt-<version>-windows-x64.zip` | Unpack it anywhere and start `pnqt.exe`. |
| Ubuntu 24.04 or newer, Debian 13, Linux Mint 22 | `pnqt_<version>_amd64.deb` | `sudo apt install ./pnqt_<version>_amd64.deb` |
| Fedora | `pnqt-<version>-1.fc<N>.x86_64.rpm` | `sudo dnf install ./pnqt-<version>-1.fc<N>.x86_64.rpm`. Built on the Fedora version in the file name; use the AppImage on another one. |
| Arch Linux | `pnqt-<version>-1-x86_64.pkg.tar.zst` | `sudo pacman -U pnqt-<version>-1-x86_64.pkg.tar.zst`. Built against the Qt that Arch had on the release day; if it stops starting after a Qt update, build it again with [`packaging/arch/PKGBUILD`](packaging/arch/PKGBUILD) or use the AppImage. |
| Any other Linux (x86_64) | `pnqt-<version>-x86_64.AppImage` | `chmod +x pnqt-<version>-x86_64.AppImage`, then start it. It brings its own Qt. |

The packages from this page do not update themselves: look at the releases page for new versions.

**Settings** are plain files in `~/.config/pnqt` on Linux and in `%LOCALAPPDATA%\pnqt` on Windows; nothing is written to the registry except file associations you ask for. **Portable use:** put an empty file called `portable` next to the program, and it keeps its settings in a `settings` folder beside itself.

For the **Tags** pane and *Jump To*, install [universal-ctags](https://github.com/universal-ctags/ctags) (`universal-ctags` on Debian and Ubuntu, `ctags` on Fedora and Arch; on Windows set its path under *Options → Tools → Tags*).

To build it yourself, see [`docs/development.md`](docs/development.md).

## Why

- **Linux lacks a modern MDI editor**, and PN-Qt brings one back.
- **PN users moving to Linux** find every menu item, dialog and option where they expect it.
- **Works with AI tools**: a built-in MCP server lets an AI assistant read and edit your documents, and shows you what it changed.
- **Fast**: it starts in a fraction of a second, even with a full session.

## Features

### Programmer's Notepad, brought into the 2020s
Almost everything PN 2.4 had is still there, in the same place: the menus, toolbars, shortcuts, docking panes, the options tree, projects (`.pnproj`), text clips, tools and the Output pane (what is missing is under [Known limits](#known-limits)). It is still a small, fast editor for people who read and write code all day: no plugins to install, no Electron, no account. What changed is under the hood: Qt 6 instead of Win32, current Scintilla and Lexilla with 54 languages, colors from shared light and dark themes, settings as plain files, and the same program on Linux and Windows.

### New
| Feature | Summary |
|---|---|
| **Replace in Files** | A fourth tab of the Find dialog. Preview every match in Find Results and tick the ones to replace; keeps each file's encoding and line endings, can write backups, and undoes the whole batch in one step. |
| **Compare and overlay** | *Tools → Compare Files…* shows two files (or windows, the saved version, the clipboard) side by side with changes highlighted. *Window → Overlay on* lays one window see-through over another, with changed lines colored. |
| **Follow Mode** | *View → Follow File* shows a growing log file live, like `tail -f`, with pause, filter and highlight patterns. Changed lines light up and fade after a reload or an AI edit. |
| **Minimap** | An overview of the whole file at the right edge of each window; click or drag to scroll. |
| **MCP server** | Lets an AI assistant read, search and edit your documents as undoable steps, read only or with full control, and point at the real menus and buttons to show you how something is done. Off by default. See [`docs/mcp.md`](docs/mcp.md). |
| **Night mode** | Dark editor and window chrome, following the system or switched by hand. |
| **Improved MDI** | *Window → Arrange Naturally* sizes the windows by their content; windows can be made transparent; a background image or gradient fills the space behind them. |
| **Other modernizations** | TOML schemes, preferences quick search, session restore, Byte View, Focus Mode, "Show me how" help mode. |

## Known limits

- **Not in PN-Qt, although PN 2.4 had it:** Python scripting (PyPN) and extensions. Scripts are programs that get the selection on standard input and whose output replaces it; bigger things go through the MCP server. There is no update check either.
- **Windows:** the installer and the program are not signed yet, so Windows warns the first time, and Windows 11 with Smart App Control switched on blocks them (see [Install](#install)); file associations are set from *Options → Integration*.
- **Large files:** PN-Qt is made for source and log files. Files over 32 MB open without syntax highlighting (you can turn it on again). Very large files (hundreds of megabytes) are slow, some actions on them (compare, Replace in Files) make the window wait, and files over 1 GB are not opened.
- **Wayland:** works, but is tested less than X11. Floating panes may not come back at the same place, because Wayland does not let a program position its windows.
- **German:** the interface and the help are complete and reviewed. Corrections are still welcome.
- **macOS** is not supported.

## Reporting a problem

Please open an [issue](https://github.com/ldornbusch/pnqt/issues) and say which package and system you use; *Help → About PN-Qt* shows the version. For a problem that could put users at risk, see [`SECURITY.md`](SECURITY.md) and do not open a public issue.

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

The built-in schemes, colors and text clips are derived from Programmer's Notepad 2 by Simon Steele. PN-Qt contains Scintilla, Lexilla and toml++ and the Unicode character names, and uses Qt 6 under the LGPL 3. Their notices are in [`THIRD-PARTY-NOTICES.txt`](THIRD-PARTY-NOTICES.txt), in every package, and in the program under *Help → About → Licenses*.
