# PN-Qt: to do

Next tasks first. When one is finished, move it to `docs/done.md`. Open items from the original PN issue list, with rationale for and against: `docs/pn-issues-review.md`.

## Next

- **Bug: Find/Replace dialog resizes vertically.** Vertical resizing adds nothing and stretches the second column (where the search runs). Allow horizontal resizing only: fixed height from the layout's size hint (e.g. `layout()->setSizeConstraint` or a fixed height after `adjustSize()`), width free. Check all tabs (Find, Replace, Find in Files, Replace in Files) and that the height still follows when a tab with more rows is shown.
- **Favorites (PN issue #178).** A Favorites menu (and pane entry) for files and folders you open often, separate from Recent Files: Add Current File, Organize Favorites (rename the menu label, reorder, remove), stored in the config dir, available to MCP. Design the details before building.
- **Remove on-disk renaming from the Projects pane.** `ProjectsPane::renameNode` renames files and folders in magic folders on disk; remove that part (see "No file renaming on disk" in CLAUDE.md). Renaming the project, virtual folders and display names stays.
- **Rework Options > Fonts and Colors > Window Background** (`src/app/MdiBackground`, options `background.*`). Today one choice of four (theme/plain/gradient/image), fixed directions (0°, 45°, 90°, radial) and `dim`. New page, **WYSIWYG** (a live preview of the MDI area with a dummy window fills the page and updates on every change), custom page like Styles, values still declared in the options registry (search, MCP):
  - **Background color** (color selector; default from the theme).
  - **[x] Second color** (color selector) → enables a gradient from the background color to the second color. **[x] Gradient type** dropdown, enabled by its own checkbox: linear, radial (circular), rectangular, conical. Without the second color, the background is plain.
  - **Angle control** for linear and conical: a circle with a line from the center; drag the line to set 0–360° (plus a number field). Disabled for radial and rectangular.
  - Rectangular has no Qt gradient: render per pixel (distance to the nearest edge); fine because the result is cached per size.
  - **Alpha start %** sits on the background color's row, **alpha stop %** on the second color's row (each next to the color at the same end of the gradient). They act on the **image**: its opacity runs from start to stop along the gradient's shape and angle. Greyed out unless the image checkbox (and a gradient type) is on; the hover text says why. Spin boxes (typing + up/down arrows, mouse wheel), 0–100 %. Their hover text ends with "Use the mouse wheel to change the value" (also on the angle field and the image alpha), translated like every tooltip. If the page ever scrolls, make sure the wheel over a spin box doesn't change a value by accident while scrolling the page (only react when hovered and the page isn't scrolling, or after a click).
  - **Layout:** controls on the left, live preview on the right; Light / Night tabs on top; "Copy to Night" / "Copy to Light" at the bottom of each tab. All percentage fields are spin boxes.
  - **[x] Image**: path field + Browse, the existing display mode dropdown (fill, stretch, center, tile), and **image alpha %** (opacity of the whole image, spin box). Final image opacity = image alpha × gradient alpha (start→stop) at that point. Images with their own alpha channel keep it.
  - Colors may have an alpha channel; gradients interpolate it (`QGradient::ComponentInterpolation`, check for muddy midpoints).
  - **Two tabs: Light and Night**, each with the full set; buttons "Copy to Night" / "Copy to Light".
  - `dim` is dropped (image alpha and alpha start/stop replace it). **No migration** of the old settings (single user); old keys can simply go.
  - Help entries for the page and each control (`tst_help`), German texts, tooltips with reasons for disabled controls.

## Open items

- **Minimap markers** (from milestone 3): search hits, bookmarks, changed lines as ticks in the minimap. Check first whether the scroll bar overview already shows them.
- **Style presets** (from milestone 4): probably drop, themes already are presets (see `docs/pn-issues-review.md`).
- **MCP tools for new languages** (`docs/missing-features.md` #60): `get_scheme`, `list_lexers`, scheme errors reported back. About half a day.
- **Show Me How inside dialogs + AI pointer** (`docs/missing-features.md` #58). About a day; the steps inside dialogs matter more than the pointer.
- **Large files, the rest** (`docs/large-files.md`): only when a real file is slow.
- **Windows signing and winget** (from milestone 7): SignPath Foundation declined in Dec 2026 for lack of public interest yet; apply again later. Alternative: Certum Open Source Code Signing (cloud version). Not planned while there are no further releases.

## Larger plans

- **LSP client** (not yet designed). Connect to external language servers (clangd, pyright, rust-analyzer, …) over stdio, like the external-tools model: PN-Qt is only the client, servers are installed separately and configured per scheme. Candidate features, all about the text in front of you: diagnostics (squiggles + Find Results/Output list), completion (feeding the existing AutoComplete), hover info, signature help, go to definition/references, rename, format document/selection, document symbols (feeding the Tags pane). Must respect the "one tool" boundary: no debugger (DAP), no build system, no project model beyond PN projects. Must not affect startup: servers start lazily on first use of a matching file, off by default. Expose LSP results to MCP. **Write `docs/lsp.md` before implementing** (scope, which features first, server config format in TOML, UI for diagnostics, failure handling when a server is missing or crashes).
