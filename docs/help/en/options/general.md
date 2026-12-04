<!-- ui: prefs.page.general -->
# General

Tools > Options > General: how PN-Qt starts, opens and saves files, and how the document tabs look.

## Settings

<!-- id: general.multipleInstances -->
### Allow multiple instances of Programmer's Notepad to start
When off, opening a file while PN-Qt is already running sends it to the running window. Turn it on if you want a separate window each time; `pnqt --allowmulti` does this for a single start.

<!-- id: general.maximizeNew -->
### Maximize new document windows
Opens new document windows maximized. When a window is already open, new ones follow it, maximized or not.

<!-- id: general.fullPath -->
### Show full file path in document windows
Shows the whole path in the window titles instead of just the file name. Useful when several open files have the same name.

<!-- id: general.newFileOnStart -->
### Start with a new, blank document
Opens an empty document when PN-Qt starts without files to open and no session to restore.

<!-- id: general.tabOrderRecent -->
### Tab order controlled by recent use
Ctrl+Tab and Ctrl+F6 go to the window you used last, like switching programs. Turn it off to step through the windows in the order they were opened.

<!-- id: general.checkUpdates -->
### Check for updates
Not available: PN-Qt has no update service. Your package manager or installer keeps it up to date.

<!-- id: general.testingReleases -->
### Look for testing releases
Not available, for the same reason as Check for updates.

<!-- id: general.backups -->
### Create backup files when saving
Keeps the previous version of a file as *name.bak* next to it each time you save.

<!-- id: general.editReadOnly -->
### Allow editing of read only files
When off, files you have no permission to write open write-protected (File > Write Protect), so you don't change them by accident. Turn it on to edit them anyway; saving then offers another location or removing the protection.

<!-- id: general.mruSize -->
### Recent files list length
How many files File > Recent Files remembers.

## Tabs

<!-- id: general.tabs -->
### Show Tabs
Shows a tab for each open document above the windows.

<!-- id: general.tabsOnlyMaximized -->
### Only show with maximized document windows
Hides the tabs while the windows are tiled or cascaded, when you can see them anyway.

<!-- id: general.tabsBottom -->
### At the bottom of the main window
Puts the tabs below the document windows instead of above them.
