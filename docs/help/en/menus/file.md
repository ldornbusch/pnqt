<!-- ui: menu.file -->
# File menu

![The File menu](../images/menus/file.png)

Opening, saving, printing and closing documents, plus projects and sessions. The keys are the defaults; **Tools > Options > Keyboard** changes them.

<!-- ui: menu.new -->
## New

New documents and projects. Below the first three entries the menu lists every scheme, so you can start a new file that is already highlighted as, say, Python or HTML.

<!-- id: file.new -->
### New document
**Default** opens a new, empty document (Ctrl+N). It uses the scheme set in **Options > Files > New Files**, plain text unless you change it.

<!-- id: file.new.project, file.new.projectGroup -->
### New projects and project groups
**Project** creates a new project in a folder you choose, optionally showing the folder's files as a magic folder; see [Projects](../guides/projects.md) and the [New Project dialog](../dialogs/new-project.md). **Project Group** closes the open projects and starts a new, empty project group, which you then fill with **File > New > Project** or **File > Open Project(s)**.

## Open and save

<!-- id: file.open -->
### Opening files
**Open** opens one or more files (Ctrl+O). The encoding is detected for you; if it guesses wrong, pick one in the dialog's **Encoding** list. See [Open and Save](../dialogs/open-save.md).

<!-- id: file.openProject, file.openWorkspace, file.saveWorkspaceAs -->
### Opening and saving project groups
**Open Project(s)** opens projects (`.pnproj`) or a project group (`.ppg`) and shows them in the [Projects pane](../panes/projects.md), while **Open Workspace** opens a project group in place of the projects that are open now. **Save Workspace As** saves the open projects as a project group, so you can open them all together later; it is greyed out while no project is open.

<!-- id: file.revert -->
### Revert
**Revert** throws away your changes and reloads the document from disk, after asking. It is greyed out for a document that has never been saved.

<!-- id: file.save, file.saveAs, file.saveAll -->
### Saving
**Save** writes the document to its file (Ctrl+S), and **Save As** saves it under a new name. **Save All** saves every document with unsaved changes (Ctrl+Shift+S). In a Diff Result window, **Save** writes the changed side back to its file.

<!-- ui: menu.file.encoding -->
## Encoding

The tick shows the encoding of the active document. Choosing another one changes how the file is written the next time you save it; the text itself stays the same. See [Encodings](../guides/encodings.md).

<!-- id: file.encoding.ansi -->
### ANSI
**ANSI** saves in the old character set that Windows used before Unicode (Western European unless you choose another in Options). Characters it cannot hold would turn into `?`, so PN-Qt warns you first.

<!-- id: file.encoding.utf8, file.encoding.utf16be, file.encoding.utf16le, file.encoding.utf8NoMark -->
### UTF-8 and UTF-16
**UTF-8** saves with a byte order mark at the start of the file, as Windows programs often expect, and **UTF-8 No Mark** leaves the mark out, the usual choice on Linux and for web files. **UTF-16 Big Endian** and **UTF-16 Little Endian** save as UTF-16 with the high or the low byte first, both with a byte order mark.

<!-- ui: menu.file.export -->
## Export

<!-- id: file.export.rtf, file.export.html -->
### Exporting with colours
**As RTF** saves a copy of the document with its colours and fonts as Rich Text, for word processors. **As HTML** saves a copy with its colours as a web page.

## Document

<!-- id: file.writeProtect -->
### Write protect
**Write protect** locks the document against changes in the editor, so you can't edit it by accident. The file on disk is not touched; choose the command again to unlock.

<!-- id: file.properties -->
### Properties
**Properties** shows the file's location, size, line, character and word counts, and lets you change its scheme, line endings, encoding and tab width (Alt+Enter). See [File Properties](../dialogs/file-properties.md).

## Close

<!-- id: file.close, file.closeAll, file.closeProject -->
### Closing documents and projects
**Close** closes the active document (Ctrl+W or Ctrl+F4). **Close All** closes every document and asks once about all unsaved changes in the [Save Modified](../dialogs/save-modified.md) list. **Close Project(s)** closes all open projects, asking first if a project has unsaved changes.

## Print

<!-- id: file.print, file.printSetup -->
### Printing
**Print** prints the document with its colours (Ctrl+P); with text selected, you can print just the selection. **Print Setup** sets the paper, margins, header and footer used for printing; see [Page Setup](../dialogs/page-setup.md).

## Recent Files and Recent Projects

These submenus list the files and projects you opened last; pick one to open it again.

<!-- ui: menu.file.sessions -->
## Sessions

A session remembers your open windows, their layout and any unsaved text. Named sessions let you switch between separate pieces of work. Below the commands, the menu lists your recent sessions. See [Sessions](../guides/sessions.md).

<!-- id: file.session.save_as, file.session.open, file.session.close -->
### Saving and switching sessions
**Save Session As** saves what you have open now, including unsaved text, as a session with a name of your choice. **Open Session** saves the current session, closes its windows and opens one you saved earlier. **Close Session** saves the current session and closes all its windows, and you go on without a session; it is greyed out when no named session is open.

## Exit

<!-- id: file.exit, file.exit.discard -->
### Quitting
**Exit** quits PN-Qt (Alt+F4). Unlike the old Programmer's Notepad it does not ask about unsaved changes: they are kept and come back at the next start, unless you turn this off in **Options > General > Session** to be asked for each file. **Exit and Discard Unsaved** quits and throws away all unsaved changes after asking once, so the files come back at the next start as they are on disk.
