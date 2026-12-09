<!-- ui: dialog.newProject -->
# New Project

**File > New > Project** creates a project file and adds it to the [Projects pane](../panes/projects.md). What projects are and how they are used is explained in [Projects, project groups and magic folders](../guides/projects.md).

![The New Project dialog](../images/dialogs/new-project.png)

<!-- id: newProject.template -->
### Template
Choose *Empty Project* or a project template. A template gives the project and its files extra settings on their **Properties** pages that tools can use, such as build options; your own templates go into the `projects` folder of PN-Qt's settings as `.pnpt` files.

<!-- id: newProject.name, newProject.folder, newProject.magic -->
### Name, folder and files
The project is saved as `name.pnproj` in the **Folder**, which starts as the current document's folder (the **...** button picks another); paths in the project are stored relative to it. **Show the folder's files (as a Magic Folder)** starts the project with a magic folder that always shows the files there, so you don't have to add them one by one. **OK** stays grayed out while the **Name** is empty, can't be a file name, or is already taken in that folder.
