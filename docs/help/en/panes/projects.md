<!-- ui: dock.projects -->
# Projects pane

**View > Windows > Project** (Alt+F6) shows the open project group, its projects and their folders and files; double-click a file to open it. What projects, groups and magic folders are, and how to set one up, is explained in [Projects, project groups and magic folders](../guides/projects.md).

<!-- id: projects.tree -->
### The project tree
The group sits at the top with its projects below it, and the active project is shown in bold. You can drag files and folders around within a project, or drop files from your file manager onto a folder to add them; a dropped folder becomes a magic folder. F2 renames the selected item, and hovering over an item shows where it lives on disk.

Everything else happens in the right-click menus, which differ a little for the group, a project, a folder, a magic folder and a file, as described below.

## The project group

Right-click the group at the top, or the empty space below the tree. **Add New Project** creates a new project in the group (the same as **File > New > Project**), **Add Existing Project** adds a `.pnproj` file you already have, and **Rename** gives the group a new name.

## Projects and folders

**Add Files** puts existing files into the project or folder; only the project's list changes, the files stay where they are. **Add New Folder** creates a folder that exists only in the project, for sorting its files, and **Add Magic Folder** (projects only) links a folder on disk that always shows what is in it. **Open All Files** opens every file of the project or folder, sub folders included, and **Sort Folders** puts the sub folders in alphabetical order.

**Set Active Project** makes this the project that project tools and *Current project* searches use, and **Save Project** writes the project file when it has unsaved changes. **Remove Project** and **Remove** take a project or folder out of the group or project without deleting anything on disk; to get rid of a project for good, delete its `.pnproj` file yourself. **Rename** changes the name, and **Properties** opens [Project Properties](../dialogs/project-properties.md), where you pick a template for a project or see how many files a folder holds.

## Magic folders

A magic folder mirrors a folder on disk, so its commands work on the real files. **Add New Folder** and **Add New File** create them on disk (a new file opens right away), **Open All Files** and **Sort Folders** work as above, and **Refresh** reads the folder again, for example after a build created new files. **Open Folder** shows it in your file manager.

**Remove** takes the magic folder out of the project and leaves its files alone; the folders inside it cannot be removed, only deleted or left out with the filter in **Properties**, which sets which files show and which files and folders are skipped. **Delete** moves a folder and everything in it to the trash after asking. **Rename** renames a folder inside the magic folder on disk, but for the magic folder itself it only changes the name shown in the project.

A project file can name files and magic folders on another computer in the network (`\\server\share\...`). PN-Qt does not look at those when the project opens, because on Windows merely looking logs you in at that computer: such a file has a plain icon and such a magic folder stays closed until you open the file or expand the folder yourself. From then on that computer is treated like your own disk.

## Files

**Open** opens the selected files, **Open and Follow** shows them live as they grow ([Follow File](../guides/follow-mode.md)), and **Open in Default Program** hands a file to the program your system uses for its type. **Compare** shows two selected files (Ctrl+click the second) side by side in a [Diff Result window](../windows/diff-result.md).

**Add Files** adds more files next to this one, and **Remove** takes the selected files out of the project without touching them on disk; both are missing for files in a magic folder, which come from the disk. **Delete** moves the file itself to the trash after asking, **Rename** renames it on disk, and **Properties** shows its path, size and date.
