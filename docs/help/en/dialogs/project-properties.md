<!-- ui: dialog.projectProperties -->
# Project Properties

![The Project Properties dialog](../images/dialogs/project-properties.png)

Right-click a project, folder, magic folder or file in the [Projects pane](../panes/projects.md) and choose **Properties**. The dialog shows what the item is and where it lives, and lets you rename it or, for a magic folder, choose which files it shows. It also opens by itself when you add a magic folder.

<!-- id: props.pages -->
### Page list
**General** for every item. A project with a template, and the files you added to it, get further pages with the template's settings.

## General

The page starts with read-only facts: the type of the item, its file or path, and the number of files in it (for a file: its size and date). A project that could not be loaded shows the reason here.

<!-- id: props.name -->
### Name
The name shown in the Projects pane, for projects and plain folders. Files and the folders inside a magic folder take their names from the disk.

For a magic folder the General page also has its filters:

![Properties of a magic folder](../images/dialogs/magic-folder-properties.png)

<!-- id: props.filter -->
### Include files
For a magic folder: which files it shows, as masks separated by `;`, for example `*.cpp;*.h`. Leave it empty to show all files.

<!-- id: props.excludeFiles -->
### Exclude files
For a magic folder: files to leave out even when they match, for example `*.o;*.tmp`.

<!-- id: props.excludeFolders -->
### Exclude folders
For a magic folder: folders that are skipped, such as `.git` or `.svn`.

<!-- id: props.template -->
### Template
For a project: the project template whose settings the project and its files get. Choosing another one changes the pages in the list at once.

## Template pages

Each setting of a template is a control on its own page. Hover one to see the name a tool uses to read it, such as `$(ProjectProp:Build.Options.Target)`; see [Tools and scripts](../guides/tools-and-scripts.md). Only the values you change are stored, the rest keep the template's defaults. Templates are `.pnpt` files in the `projects` folder of PN-Qt's settings.

### Help
Opens this page (F1 does the same).
