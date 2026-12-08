<!-- ui: prefs.page.general -->
# General

**Tools > Options > General** decides how PN-Qt starts, how it opens and saves files, and how the document windows and their tabs behave. Its sub-pages cover the interface, sessions, confirmations, the keyboard and the editor itself.

<!-- id: general.multipleInstances, general.newFileOnStart, general.mruSize, general.checkUpdates, general.testingReleases -->
### Starting PN-Qt
With **Allow multiple instances of Programmer's Notepad to start** off, opening a file while PN-Qt is already running sends it to the running window; turn it on for a separate window each time, or start once with `pnqt --allowmulti`. **Start with a new, blank document** opens an empty document when there are no files to open and no session to restore, and **Recent files list length** sets how many files **File > Recent Files** remembers. **Check for updates** and **Look for testing releases** stay greyed out: PN-Qt does not look for updates itself, new versions are on its releases page on GitHub.

<!-- id: general.maximizeNew, general.fullPath, general.tabOrderRecent -->
### Document windows
**Maximize new document windows** opens new windows maximized; once a window is open, new ones follow it, maximized or not; a new window that is not maximized gets the size of the active one, a little further down and right, or three quarters of the space when there is none. **Show full file path in document windows** puts the whole path in the window titles, which helps when several files have the same name. With **Tab order controlled by recent use**, Ctrl+Tab and Ctrl+F6 go to the window you used last, like switching programs; without it they step through the windows in the order they were opened.

<!-- id: general.backups, general.editReadOnly, general.autoReload -->
### Backups, read-only and changed files
**Create backup files when saving** keeps the previous version of a file as *name.bak* next to it each time you save. With **Allow editing of read-only files** off, files you have no permission to write open write-protected, so you don't change them by accident; with it on you can edit them, and saving then offers another location or removing the protection. **Reload files changed by other programs without asking** reloads a document without unsaved changes as soon as its file changes on disk (a generator, `git pull`, an AI agent), and the changed lines light up; documents with unsaved changes still ask.

<!-- id: general.tabs, general.tabsOnlyMaximized, general.tabsBottom -->
### Tabs
**Show Tabs** shows a tab for each open document above the windows. **Only show with maximized document windows** hides them while the windows are tiled or cascaded and you can see them anyway, and **At the bottom of the main window** puts the tabs below the windows.
