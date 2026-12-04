<!-- ui: prefs.page.session -->
# Session

**Tools > Options > General > Session** decides what PN-Qt remembers when you close it and brings back on the next start: open files, projects, window layout and panes, and even unsaved text. The [Sessions](../guides/sessions.md) guide explains named sessions and how this works.

<!-- id: general.rememberSession, general.keepUnsaved, general.storeUndo -->
### What comes back
**Restore previous session on start** brings back your open files, projects, window layout and panes as you left them; turn it off to start fresh each time. **Keep unsaved changes on exit without asking** closes PN-Qt straight away and keeps unsaved and new documents, changes included; turn it off to be asked about each modified file when quitting. **Store undo history** also keeps the undo history of those documents, so **Undo** still works after a restart, at the cost of extra disk space.

<!-- id: general.autosaveSeconds, general.maxBufferMB -->
### Autosave
**Autosave the session every** saves the session in the background at this interval, so little is lost if PN-Qt or the computer crashes; 0 saves only when quitting. Unsaved documents larger than **Autosave unsaved documents up to** are kept only when you quit, so that the autosave stays quick.

<!-- id: general.restoreFindResults, general.missingFiles -->
### Find Results and missing files
**Restore the Find Results** brings back the results of your last Find in Files. For files that were moved or deleted since the last session, you choose between a placeholder window, where you can locate the file or close it, and leaving them out; a missing file with unsaved changes always comes back with its text.
