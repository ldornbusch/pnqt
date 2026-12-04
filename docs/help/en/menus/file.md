<!-- ui: menu.file -->
# File menu

![The File menu](../images/menus/file.png)

Opening, saving, printing and closing documents, plus projects and sessions. The keys are the defaults; Tools > Options > Keyboard changes them.

<!-- ui: menu.new -->
## New

New documents and projects. Below the first three entries the menu lists every scheme, so you can start a new file that is already highlighted as, say, Python or HTML.

<!-- id: file.new -->
### Default
Opens a new, empty document (Ctrl+N). It uses the scheme set in Options > Files > New Files, plain text unless you change it.

<!-- id: file.new.project -->
### Project
Creates a new project in a folder you choose, optionally showing the folder's files as a magic folder. See [Projects](../guides/projects.md) and the [New Project dialog](../dialogs/new-project.md).

<!-- id: file.new.projectGroup -->
### Project Group
Closes the open projects and starts a new, empty project group. Add projects to it with *File > New > Project* or *File > Open Project(s)*.

## Open and save

<!-- id: file.open -->
### Open
Opens one or more files (Ctrl+O). The encoding is detected for you; if it guesses wrong, pick one in the dialog's **Encoding** list. See [Open and Save](../dialogs/open-save.md).

<!-- id: file.openProject -->
### Open Project(s)
Opens projects (`.pnproj`) or a project group (`.ppg`) and shows them in the [Projects pane](../panes/projects.md).

<!-- id: file.openWorkspace -->
### Open Workspace
Opens a project group (`.ppg`) in place of the projects that are open now.

<!-- id: file.revert -->
### Revert
Throws away your changes and reloads the document from disk, after asking. Greyed out for a document that has never been saved.

<!-- id: file.save -->
### Save
Saves the document (Ctrl+S). In a Diff Result window it saves the changed side back to its file.

<!-- id: file.saveAs -->
### Save As
Saves the document under a new name.

<!-- id: file.saveAll -->
### Save All
Saves every document with unsaved changes (Ctrl+Shift+S).

<!-- id: file.saveWorkspaceAs -->
### Save Workspace As
Saves the open projects as a project group (`.ppg`), so you can open them all together later. Greyed out while no project is open.

<!-- ui: menu.file.encoding -->
## Encoding

The tick shows the encoding of the active document. Choosing another one changes how the file is written the next time you save it; the text itself stays the same. See [Encodings](../guides/encodings.md).

<!-- id: file.encoding.ansi -->
### ANSI
Saves in the old character set that Windows used before Unicode (Western European unless you choose another in Options). Characters it cannot hold would turn into `?`, so PN-Qt warns you first.

<!-- id: file.encoding.utf8 -->
### UTF-8
Saves as UTF-8 with a byte order mark at the start of the file, as Windows programs often expect.

<!-- id: file.encoding.utf16be -->
### UTF-16 Big Endian
Saves as UTF-16 with the high byte first, with a byte order mark.

<!-- id: file.encoding.utf16le -->
### UTF-16 Little Endian
Saves as UTF-16 with the low byte first, with a byte order mark.

<!-- id: file.encoding.utf8NoMark -->
### UTF-8 No Mark
Saves as UTF-8 without a byte order mark, the usual choice on Linux and for web files.

<!-- ui: menu.file.export -->
## Export

<!-- id: file.export.rtf -->
### As RTF
Saves a copy of the document with its colours and fonts as Rich Text, for word processors.

<!-- id: file.export.html -->
### As HTML
Saves a copy of the document with its colours as a web page.

## Document

<!-- id: file.writeProtect -->
### Write protect
Locks the document against changes in the editor, so you can't edit it by accident. The file on disk is not touched; choose the command again to unlock.

<!-- id: file.properties -->
### Properties
Shows the file's location, size, line, character and word counts, and lets you change its scheme, line endings, encoding and tab width (Alt+Enter). See [File Properties](../dialogs/file-properties.md).

## Close

<!-- id: file.close -->
### Close
Closes the active document (Ctrl+W or Ctrl+F4).

<!-- id: file.closeProject -->
### Close Project(s)
Closes all open projects, asking first if a project has unsaved changes.

<!-- id: file.closeAll -->
### Close All
Closes every document, asking once about all unsaved changes in the [Save Modified](../dialogs/save-modified.md) list.

## Print

<!-- id: file.print -->
### Print
Prints the document with its colours (Ctrl+P). With text selected, you can print just the selection.

<!-- id: file.printSetup -->
### Print Setup
Sets the paper, margins, header and footer used for printing. See [Page Setup](../dialogs/page-setup.md).

## Recent Files and Recent Projects

These submenus list the files and projects you opened last; pick one to open it again.

<!-- ui: menu.file.sessions -->
## Sessions

A session remembers your open windows, their layout and any unsaved text. Named sessions let you switch between separate pieces of work. Below the commands, the menu lists your recent sessions. See [Sessions](../guides/sessions.md).

<!-- id: file.session.save_as -->
### Save Session As
Saves what you have open now, including unsaved text, as a session with a name of your choice.

<!-- id: file.session.open -->
### Open Session
Saves the current session, closes its windows and opens a session you saved earlier.

<!-- id: file.session.close -->
### Close Session
Saves the current session and closes all its windows; you go on without a session. Greyed out when no named session is open.

## Exit

<!-- id: file.exit -->
### Exit
Quits PN-Qt (Alt+F4). Unlike the old Programmer's Notepad it does not ask about unsaved changes: they are kept and come back at the next start. Turn this off in Options > General > Session to be asked for each file.

<!-- id: file.exit.discard -->
### Exit and Discard Unsaved
Quits and throws away all unsaved changes, after asking once. At the next start the files come back as they are on disk.
