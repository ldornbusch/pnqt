<!-- order: 1 -->
# Projects, project groups and magic folders

A **project** is a list of files that belong together: the sources of a program, the chapters of a book, a website. It does not move or copy anything; it only remembers where the files are, so you can open, search and run tools on them as one. PN-Qt reads and writes PN's own files, so projects made with Programmer's Notepad 2.4 work unchanged.

## The three things

| | What it is | File |
|---|---|---|
| **Project** | Files and folders you add by hand, in your own order | `name.pnproj` |
| **Project group** | Several projects open together (PN also calls it a *workspace*) | `name.ppg` |
| **Magic folder** | A folder inside a project that always shows what is on disk | part of the `.pnproj` |

The [Projects pane](../panes/projects.md) (**View > Windows > Project**, Alt+F6) shows the group at the top, its projects below, and their folders and files.

## Project or magic folder?

Use plain folders when you want to choose the files yourself: only what you add is in the project. Use a magic folder when the project is simply "everything in this directory". New files on disk appear by themselves and deleted ones disappear; filters choose which files show (for example `*.cpp;*.h`), and folders such as `.git` are left out. You can mix both in one project.

## Tutorial: a project for an existing source folder

1. Choose **File > New > Project**. Pick **Empty Project**, give it a name and choose the folder that holds your sources.
2. Tick **Show the folder's files (as a Magic Folder)** and click **OK**. The new project appears in the **Projects** pane with every file of the folder.
3. Right-click the magic folder, choose **Properties** and set the filter to `*.c;*.h` to hide everything else.
4. Double-click a file to open it. **Search > Find in Files** with **Find where** set to **Current project** now searches only the project.
5. **File > Save Workspace As** saves the project group, so that **File > Open Workspace** (or the next start) brings back all its projects.

## Example: a group with two projects

```
Project Group "Website"          website.ppg
├── Project "Frontend"           frontend/frontend.pnproj
│   └── Magic folder "src"       *.html;*.css;*.js
└── Project "Tools"              tools/tools.pnproj
    ├── build.sh                 (added by hand)
    └── deploy.sh                (added by hand)
```

The group file only lists the two projects; each project lives in its own `.pnproj` next to its files. Paths are stored relative to the project file, so the folder can be moved or shared.

## Good to know

The active project (bold in the pane; right-click it and choose **Set Active Project**) is the one that project tools and **Current project** searches use. **Remove** takes a file out of the project and leaves it on disk; **Delete** moves the file itself to the trash.

Open projects come back at the next start, like the open documents. Tools can be limited to one kind of project in **Tools > Options > Tools > Project Tools**.
