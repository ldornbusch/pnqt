# Writing the help

The files here are the help built into PN-Qt (Help > Contents, F1) and the source of the project wiki, which a GitHub Action generates from them. Edit them here, never in the wiki.

## Layout

```
docs/help/<language>/
  index.md      the overview
  guides/       longer explanations with examples and tutorials
  menus/        one page per menu, every command
  dialogs/      one page per dialog, every field and button
  panes/        the docking panes
  windows/      the document window, toolbars and bars, the Diff Result window
  options/      one page per Tools > Options page, every option
  images/       screenshots (generated, see below)
```

## Markers

The app finds the help for what you are on through object names, written as HTML comments that neither the help window nor the wiki shows:

- `<!-- ui: menu.file, menu.new -->` at the top of a page (or before a `##` section): F1 on these menus, dialogs, panes or options pages opens this page.
- `<!-- id: file.save -->` on the line before a `###` heading: the entry for that command, option or control. F1 on it scrolls to the entry, and MCP's `help_for_ui` returns it.
- `<!-- order: 2 -->` sorts a page within its section of the contents.

`tst_help` checks that every id exists in the app, that every menu command, option, pane and dialog has its entry, that links work, and that no page still says TODO.

## Style

- Write for someone using the editor, in plain words. Say what the item does and why you would use it; leave out how it is built.
- Keep entries short. A standard command (Copy, Save As) gets one sentence; most entries need two or three. If something needs more, write a guide and link to it.
- Start entries with a verb: "Copies the selection to the clipboard (Ctrl+C)." Mention the default shortcut in brackets.
- Name menus and buttons as they appear: *View > Windows > Tags*, **OK**.
- Don't quote numbers or rules from the specs unless the user sees them (a default value is fine).

## Screenshots

Every menu and dialog page starts with a screenshot under its heading (Find and Replace has none). Regenerate them after UI changes:

```sh
PNQT_HELP_SHOTS=docs/help/en/images QT_QPA_PLATFORM=offscreen ./build/tests/tst_help screenshots
```

Stubs for new menu commands or options: `PNQT_HELP_SKELETON=<dir> ./build/tests/tst_help skeleton`.
