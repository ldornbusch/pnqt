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
- `<!-- id: file.save -->` on the line before a `###` heading: the entry for that command, option or control. F1 on it scrolls to the entry, and MCP's `help_for_ui` returns it. One entry can stand for several related items: `<!-- id: diff.copyToLeft, diff.copyToRight -->`.
- `<!-- order: 2 -->` sorts a page within its section of the contents.

`tst_help` checks that every id exists in the app, that every menu command, option, pane and dialog has its entry, that links work, and that no page still says TODO.

## Style

- Write for someone using the editor, in plain words. Say what the item does and why you would use it; leave out how it is built.
- Write flowing text, not a list of one-line headings. Items that belong together share one entry: pairs such as Scroll Left and Scroll Right or Next and Previous Difference, and families such as Add Files, Add New Folder and Add Magic Folder. Give the entry a heading that names the group ("Adding files and folders") and a short paragraph that covers them all.
- Group by task, the way the menu or dialog groups its items (usually what sits between two separators): undo and the clipboard, opening, saving, closing. Say each thing once; if saving project groups is explained under saving, don't repeat it under opening.
- Every menu, dialog and pane page starts with a short introduction (one to five sentences) on what it is for.
- Describe the feature as it is. Comparisons with the original Programmer's Notepad belong in the project docs, not in the help.
- Add a heading only where someone would look something up. Something that needs no explanation can be a half sentence inside a related entry.
- Keep entries to a few sentences. If something needs more, write a guide and link to it.
- Set the exact names from the application in bold: menu commands and paths (**View > Windows > Tags**), buttons (**OK**, **Add Files...** as **Add Files**), field and option labels (**Match case**). Shortcuts stay plain in brackets: (Ctrl+F).
- Don't quote numbers or rules from the specs unless the user sees them (a default value is fine).
- Other languages: the same pages, markers and entries as English (`tst_help` compares them); bold names exactly as the translated app shows them; key names as Qt shows them in that language (German: Strg, Umschalt, Leertaste, Hoch, Herunter, Links, Rechts, Entf, Einfg).

## Screenshots

Every menu and dialog page has a screenshot after its introduction (Find and Replace and About have none). Regenerate them after UI changes:

```sh
PNQT_HELP_SHOTS=docs/help/en/images QT_QPA_PLATFORM=offscreen ./build/tests/tst_help screenshots
PNQT_HELP_LANG=de PNQT_HELP_SHOTS=docs/help/de/images QT_QPA_PLATFORM=offscreen ./build/tests/tst_help screenshots
```

Screenshots never show anything personal. The run uses a demo home that appears as `/home/user`, an example file dated 15 January 2026, and UTC. It fails if a dialog still shows your user or host name, your home folder, `/tmp`, today's date or your time zone. When you add a dialog with paths or dates, fill it with demo data the same way.

Stubs for new menu commands or options: `PNQT_HELP_SKELETON=<dir> ./build/tests/tst_help skeleton`.
