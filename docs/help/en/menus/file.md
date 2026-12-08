<!-- ui: menu.file -->
<!-- order: 1 -->
# File menu

The File menu is about getting documents in and out of the editor: creating, opening, saving, printing and closing them. It also opens and saves projects and sessions, so a whole piece of work comes back with one command. The shortcuts shown are the defaults; **Tools > Options > General > Keyboard** changes them.

![The File menu](../images/menus/file.png)

<!-- ui: menu.new -->
<!-- id: file.new, file.new.project, file.new.projectGroup -->
### New
**New > Default** (Ctrl+N) opens an empty document with the scheme set in **Tools > Options > Files > New Files**, plain text unless you change it; the schemes listed below it start a document that is already highlighted as, say, Python or HTML. **New > Project** creates a project in a folder you choose, optionally showing the folder's files as a magic folder ([New Project](../dialogs/new-project.md)), and **New > Project Group** closes the open projects and starts an empty group. What projects and groups are is explained in [Projects](../guides/projects.md).

<!-- id: file.open, file.openProject, file.openWorkspace -->
### Opening
**Open** (Ctrl+O) opens one or more files; the encoding is detected for you, and if the guess is wrong you can pick one in the dialog's **Encoding** list ([Open and Save](../dialogs/open-save.md)). **Open Project(s)** adds projects (`.pnproj`) or a project group (`.ppg`) to the [Projects pane](../panes/projects.md), while **Open Workspace** opens a project group in place of the projects that are open now.

<!-- id: file.revert -->
### Revert
**Revert** throws away your changes and reloads the document from disk, after asking. It is greyed out for a document that has never been saved.

<!-- id: file.save, file.saveAs, file.saveAll, file.saveWorkspaceAs -->
### Saving
**Save** (Ctrl+S) writes the document to its file, **Save As** saves it under a new name, and **Save All** (Ctrl+Shift+S) saves every document with unsaved changes. **Save Workspace As** saves the open projects as a project group, so that **Open Workspace** brings them all back together. In a Diff Result window, **Save** writes the changed side back to its file.

<!-- ui: menu.file.encoding, menu.file.export -->
<!-- id: file.encoding.ansi, file.encoding.utf8, file.encoding.utf8NoMark, file.encoding.utf16be, file.encoding.utf16le, file.export.rtf, file.export.html -->
### Encoding and export
The tick in **Encoding** shows how the active document is stored, and choosing another one changes how it is written the next time you save; the text itself stays the same, but the document counts as modified until then. **UTF-8** is the usual choice today, **UTF-8 with BOM** adds a byte order mark that some Windows programs expect, **UTF-16 Big Endian** and **UTF-16 Little Endian** store two bytes per character, and **ANSI** is the old one-byte character set, which cannot hold every character, so you are warned first. The [Encodings](../guides/encodings.md) guide explains them in detail. **Export > As RTF** and **Export > As HTML** save a copy of the document with its colours, for a word processor or a web page.

<!-- id: file.reinterpret.utf8, file.reinterpret.utf16le, file.reinterpret.utf16be, file.reinterpret.ansi -->
### Reinterpret As
**Encoding > Reinterpret As** reads the file's bytes again as another encoding, when the text was read wrongly: a UTF-8 file shown as ANSI has `Ã©` where `é` belongs, and **Reinterpret as UTF-8** fixes it. Unlike the choices above, this changes the text and keeps the bytes; it becomes the document's encoding, and Ctrl+Z brings the old text back. See [Looking at the bytes](../guides/byte-view.md).

<!-- id: file.writeProtect, file.properties -->
### Write Protect and properties
**Write Protect** locks the document against changes in the editor, so you can't edit it by accident; the file on disk is not touched, and choosing the command again unlocks it. **Properties** (Alt+Enter) shows the file's location, size and line, character and word counts, and lets you change its scheme, line endings, encoding and tab width ([File Properties](../dialogs/file-properties.md)).

<!-- id: file.close, file.closeAll, file.closeProject -->
### Closing
**Close** (Ctrl+W or Ctrl+F4) closes the active document and **Close All** closes every document, asking once about all unsaved changes in the [Save Modified](../dialogs/save-modified.md) list. **Close Project(s)** closes the open projects, asking first if one has unsaved changes.

<!-- id: file.print, file.printSetup -->
### Printing
**Print** (Ctrl+P) prints the document with its colours; with text selected, you can print just the selection. **Print Setup** sets the paper, margins, header and footer ([Page Setup](../dialogs/page-setup.md)).

<!-- ui: menu.file.sessions -->
<!-- id: file.session.save_as, file.session.open, file.session.close -->
### Recent files and sessions
**Recent Files** and **Recent Projects** list what you opened last; pick an entry to open it again. A session remembers your open windows, their layout and any unsaved text, and named sessions let you switch between separate pieces of work: **Sessions > Save Session As** saves what is open now under a name, **Open Session** switches to a saved one (your recent sessions are listed below the commands), and **Close Session** saves the current session and closes its windows. See [Sessions](../guides/sessions.md).

<!-- id: file.exit, file.exit.discard -->
### Exit
**Exit** (Alt+F4) quits PN-Qt without asking about unsaved changes: they are kept and come back at the next start. If you'd rather be asked for each file, change that in **Tools > Options > General > Session**. **Exit and Discard Unsaved** quits and throws away all unsaved changes after asking once, so the files come back as they are on disk.
