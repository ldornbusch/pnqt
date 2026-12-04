<!-- ui: dialog.newProject -->
# New Project

![The New Project dialog](../images/dialogs/new-project.png)

**File > New > Project** creates a project file and adds it to the [Projects pane](../panes/projects.md). See [Projects, project groups and magic folders](../guides/projects.md) for what a project is.

<!-- id: newProject.template -->
### Template
Choose *Empty Project* or a project template. A template gives the project and its files extra settings (on their **Properties** pages) that tools can use, for example build options. You can add your own templates as `.pnpt` files in the `projects` folder of PN-Qt's settings folder.

<!-- id: newProject.name, newProject.folder -->
### Name and folder
The project file is saved as `name.pnproj` in the **Folder**, which starts as the current document's folder; the **...** button next to it chooses another one. Paths in the project are stored relative to this folder. **OK** stays greyed out while the **Name** is empty, contains characters a file name cannot have, or a project of that name already exists in the folder.

<!-- id: newProject.magic -->
### Show the folder's files (as a Magic Folder)
Starts the project with a magic folder that always shows the files in the chosen folder, so you don't have to add them one by one. Turn it off to start with an empty project and add files yourself.
