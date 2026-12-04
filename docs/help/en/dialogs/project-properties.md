<!-- ui: dialog.projectProperties -->
# Project Properties

Right-click a project, folder, magic folder or file in the [Projects pane](../panes/projects.md) and choose **Properties** to see what the item is and where it lives. Here you rename projects and folders, choose a project's template, and set which files a magic folder shows; the dialog also opens by itself when you add a magic folder.

![The Project Properties dialog](../images/dialogs/project-properties.png)

<!-- id: props.pages, props.name, props.template -->
### The General page
Every item has a **General** page, which starts with read-only facts: the kind of item, its file or path and how many files it holds (for a file, its size and date), or why a project could not be loaded. **Name** is the name shown in the Projects pane; files and the folders inside a magic folder take theirs from the disk. For a project, **Template** chooses the project template, and a project with a template, and the files you added to it, get further pages in the list on the left.

<!-- id: props.filter, props.excludeFiles, props.excludeFolders -->
### Magic folder filters
For a magic folder the General page also sets which files show up:

![Properties of a magic folder](../images/dialogs/magic-folder-properties.png)

**Include files** takes masks separated by `;`, for example `*.cpp;*.h`, or stays empty to show every file. **Exclude files** leaves files out even when they match, such as `*.o;*.tmp`, and **Exclude folders** names folders to skip, such as `.git` or `.svn`.

### Template pages
Each setting of a template is a control on its own page. Hover one to see the name a tool uses to read it, such as `$(ProjectProp:Build.Options.Target)` ([Tools and scripts](../guides/tools-and-scripts.md)); only the values you change are stored, the rest keep the template's defaults. Templates are `.pnpt` files in the `projects` folder of PN-Qt's settings.
