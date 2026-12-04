<!-- ui: prefs.page.general -->
# General

**Tools > Options > General**: how PN-Qt starts, opens and saves files, and how the document tabs look.

## Settings

<!-- id: general.multipleInstances, general.newFileOnStart -->
### Starting PN-Qt
With **Allow multiple instances of Programmer's Notepad to start** off, opening a file while PN-Qt is already running sends it to the running window. Turn it on if you want a separate window each time; `pnqt --allowmulti` does this for a single start. **Start with a new, blank document** opens an empty document when PN-Qt starts without files to open and no session to restore.

<!-- id: general.maximizeNew, general.fullPath -->
### Document windows
**Maximize new document windows** opens new windows maximized; when a window is already open, new ones follow it, maximized or not. **Show full file path in document windows** puts the whole path in the window titles instead of just the file name, which helps when several open files have the same name.

<!-- id: general.tabOrderRecent -->
### Tab order controlled by recent use
With this on, Ctrl+Tab and Ctrl+F6 go to the window you used last, like switching programs. Turn it off to step through the windows in the order they were opened.

<!-- id: general.backups, general.editReadOnly -->
### Backups and read-only files
**Create backup files when saving** keeps the previous version of a file as *name.bak* next to it each time you save. With **Allow editing of read only files** off, files you have no permission to write open write-protected (**File > Write Protect**), so you don't change them by accident. Turn it on to edit them anyway; saving then offers another location or removing the protection.

<!-- id: general.mruSize -->
### Recent files list length
How many files **File > Recent Files** remembers.

<!-- id: general.checkUpdates, general.testingReleases -->
### Updates
**Check for updates** and **Look for testing releases** are not available: PN-Qt has no update service, and your package manager or installer keeps it up to date.

## Tabs

<!-- id: general.tabs, general.tabsOnlyMaximized, general.tabsBottom -->
### Document tabs
**Show Tabs** shows a tab for each open document above the windows. **Only show with maximized document windows** hides them while the windows are tiled or cascaded, when you can see the windows anyway, and **At the bottom of the main window** puts the tabs below the document windows instead of above them.
