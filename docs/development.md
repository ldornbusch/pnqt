# Developing PN-Qt

How the code is laid out, how to build and test it, and where the project stands. Working notes for AI-assisted development are in [`CLAUDE.md`](../CLAUDE.md).

## Code layout

```
src/
  app/        main window (QMainWindow + QMdiArea), menus, toolbars, docks
  editor/     EditorChild (QMdiSubWindow wrapping Scintilla), file encodings, commands,
              minimap, byte view, change highlights
  schemes/    TOML schemes + themes, Lexilla binding, night mode, PN .scheme importer,
              lexers/ for languages Lexilla lacks (Velocity, log files)
  features/   find/replace (+ in files), window overlay + LineDiff, tags, follow mode,
              navigation history, encoding fixes
  clips/      text clips and the Text Clips pane
  projects/   PN project files, project groups, the Projects pane
  tools/      user tools and the Output pane
  diff/       Myers diff engine (background thread), Diff Result window
  prefs/      settings registry (Options.cpp), Options dialog + quick search, keyboard and styles pages
  mcp/        MCP server and its tools
  guidance/   the "show me how" overlay that points at real menus, buttons and options
  help/       the help window and F1 lookup (texts: docs/help/<language>/)
  session/    session restore, autosave of unsaved text, named sessions
  settings/   INI/TOML settings files (no registry), keyboard map
data/
  schemes/    built-in language schemes (*.toml), compiled into the binary
  themes/     built-in themes: light.toml, night.toml
tests/        Qt Test unit tests (ctest)
third_party/  vendored Scintilla 5.6.9 (Qt port), Lexilla 5.5.5, toml++ 3.4.0
```

Main design decisions:
- **Qt 6 Widgets, C++17, CMake + Ninja.**
- **Scintilla and Lexilla are vendored** in `third_party/` (Scintilla's own Qt port), not taken from the distro's QScintilla.
- **One settings registry.** Each option is declared once (key, type, default, label, page, keywords). The registry builds the preference pages, the quick-search index, and the setting IDs the MCP server uses.
- **Stable IDs for every UI element and setting**, so the MCP guidance overlay can point at them.
- **Lazy startup.** Docks, dialogs, the diff window and the search index are created on first use, and the MCP server starts after the first paint.
- **Settings are plain files** in the config directory, also on Windows (no Windows registry).

## Building

Requires Qt ≥ 6.4 (Widgets, Core5Compat; DBus on Linux), CMake ≥ 3.21, Ninja and a C++17 compiler. Scintilla, Lexilla and toml++ are vendored in `third_party/`.

```sh
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build          # unit tests
./build/pnqt [files...]
./build/pnqt --startup-time     # prints time to first paint and quits
```

On Ubuntu 24.04 (or a distrobox/container based on it):

```sh
sudo apt install build-essential cmake ninja-build git qt6-base-dev qt6-tools-dev qt6-l10n-tools qt6-5compat-dev libgl1-mesa-dev
```

On Windows the program is built with MSVC and the Qt from the Qt installer (see `.github/workflows/build.yml` for the exact steps). MinGW is not tried.

The packages (.deb, .rpm, Arch package, AppImage, Windows zip) are made by that workflow; `packaging/arch/PKGBUILD` is the Arch recipe.

## Making a release

1. **Freeze.** Only crashes, data loss and problems found while testing go in from here.
2. **Build.** Start the workflow by hand (`gh workflow run build.yml --ref main`) and wait until every job is green.
3. **Test the packages** from that run (the artifacts at the bottom of the run's page): the Windows installer and zip on Windows, the AppImage on Wayland and X11, the .deb, .rpm and Arch package. Check that the version in `CMakeLists.txt` and `packaging/arch/PKGBUILD` is the one to release.
4. **Tag** the tested commit (`git tag v0.1.0 && git push origin v0.1.0`; `-rc1` and similar make a pre-release). The workflow builds everything again, adds build attestations and puts the files with `SHA256SUMS.txt` into a draft release. Nothing is public yet.
5. **Scan the Windows files.** Download the zip and the installer from the draft, upload both on [virustotal.com](https://www.virustotal.com), and add the two report links to the release notes. One or two warnings from lesser-known scanners are common for new unsigned programs; a warning from Microsoft Defender itself is sent to Microsoft as a false positive before publishing.
6. **Check the draft**: all files there, the release notes readable, an attestation checks out (`gh attestation verify <file> --repo ldornbusch/pnqt`).
7. **Publish** the draft.

## Roadmap

1. ✅ **Skeleton.** CMake, main window, MDI, open/save, Scintilla + Lexilla, TOML schemes, night mode.
2. ✅ **PN menus.** Menus, toolbars and shortcuts; find/replace; recent files; Window menu.
3. ✅ **Docks and diff.** Output + user tools, Find in Files, Replace in Files, Text Clips, Projects; Diff Result window; minimap; window overlay (visual diff of two MDI windows). File Browser, Open Files, Tags (universal-ctags; Jump To, Go to Definition) and Scripts panes (stdin/stdout filter scripts, recorded macros); project templates (PN .pnpt). Still open: markers in the minimap.
4. ✅ **Options.** Settings registry, Options dialog in PN's layout with quick search, keyboard mapping, theme style editor, PN `.scheme` importer, 54 schemes (PN's full set plus Go, BASIC, Inno Setup, Velocity and log files), transparency slider for any window. Still open: style presets.
5. ✅ **MCP server.** Documents, editing, search/replace, diff, commands, projects, settings; read only or full control.
6. ✅ **Show me how.** The guidance overlay that points at real menus, buttons and options.
7. 🟡 **Packaging.** AppImage, .deb, .rpm and an Arch package for Linux and a zip and an installer (Inno Setup, `packaging/windows/pnqt.iss`) for Windows are built by the GitHub workflow and published as releases; tested on Wayland and on Windows 10. Still open: signing the Windows program.

### Platform decisions
- **Wayland and X11** are both supported from the start (tested mainly on X11, Wayland checked before each release).
- **No embedded Python.** PN's PyPN scripting is replaced by a simple script hook (selection or document in on stdin, result out on stdout), replayable macros, and the MCP server.
- **Same options on every platform**, with native backends: file associations use the registry on Windows and `.desktop`/MIME entries on Linux. Options that exist on only one platform are shown disabled elsewhere.
