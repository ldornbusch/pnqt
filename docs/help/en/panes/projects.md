<!-- ui: dock.projects -->
# Projects pane

View > Windows > Project (Alt+F6) shows the open project group, its projects and their folders and files. Double-click a file to open it. What projects, groups and magic folders are, and how to set one up, is explained in [Projects, project groups and magic folders](../guides/projects.md).

<!-- id: projects.tree -->
### Project tree
The group at the top, the projects below it; the active project is shown in bold. Drag files and folders to move them within a project, or drop files from your file manager onto a folder to add them (a dropped folder becomes a magic folder). F2 renames the selected item; hover over an item to see where it lives on disk.

## Project group menu

Right-click the group at the top, or the empty space below the tree.

### Add New Project
Creates a new project and adds it to the group (the same as File > New > Project).

### Add Existing Project...
Adds a `.pnproj` file you already have to the group.

### Rename
Gives the group a new name.

## Project menu

### Add Files...
Adds files to the project. Only the list in the project changes; the files stay where they are.

### Add New Folder
Adds a folder to the project for sorting its files. It exists only in the project, not on disk.

### Add Magic Folder...
Adds a folder from disk that always shows the files that are in it.

### Open All Files
Opens every file of the project.

### Set Active Project
Makes this the project that project tools and "Current project" searches use. Greyed out if it already is the active one.

### Save Project
Saves the project file. Greyed out when there is nothing to save.

### Remove Project
Takes the project out of the group; the project file and its files stay on disk. Delete Project stays greyed out: to get rid of a project for good, delete its `.pnproj` file yourself.

### Rename and Properties
Rename changes the project's name; Properties shows its file and lets you pick a template ([Project Properties](../dialogs/project-properties.md)).

## Folder menu

For folders you added to a project yourself.

### Add Files... and Add New Folder
Add files or a sub folder to this folder.

### Open All Files
Opens every file in the folder and its sub folders.

### Sort Folders
Sorts the sub folders of this folder by name.

### Remove
Takes the folder and its entries out of the project. Nothing is deleted on disk.

### Rename and Properties
Rename the folder, or see how many files it holds.

## Magic folder menu

For a magic folder and the folders inside it.

### Add New Folder and Add New File...
Create a real folder or file on disk inside this folder; a new file opens right away.

### Open All Files and Sort Folders
Open every file the magic folder shows, or sort its sub folders by name.

### Refresh
Reads the folder from disk again, for example after a program created new files in it.

### Remove
Takes the magic folder out of the project; its files stay on disk. Folders inside a magic folder cannot be removed, only deleted or left out through the filter in Properties.

### Delete
Moves the folder and everything in it to the trash, after asking.

### Rename
Renames a folder inside the magic folder on disk. For the magic folder itself it only changes the name shown in the project.

### Open Folder
Opens the folder in your file manager.

### Properties
Sets which files the magic folder shows and which files and folders it leaves out.

## File menu

### Open
Opens the selected files.

### Open in Default Program
Opens the file in the program your system uses for its type.

### Compare
Compares two selected files (Ctrl+click the second) in a [Diff Result window](../windows/diff-result.md).

### Add Files... and Remove
Add more files next to this one, or take the selected files out of the project without touching them on disk. Not available for files in a magic folder, which come from the disk.

### Delete
Moves the file itself to the trash, after asking.

### Rename and Properties
Rename changes the file name on disk; Properties shows its path, size and date.
