<!-- ui: prefs.page.session -->
# Session

**Tools > Options > General > Session**: what PN-Qt remembers when you close it and brings back on the next start. See [Sessions](../guides/sessions.md) for more.

## Session

<!-- id: general.rememberSession -->
### Restore previous session on start
Brings back your open files, projects, window layout and panes as they were when you closed PN-Qt. Turn it off to start fresh each time.

<!-- id: general.keepUnsaved, general.storeUndo -->
### Unsaved changes and undo
**Keep unsaved changes on exit without asking** closes PN-Qt straight away and keeps unsaved and new documents for the next start, changes included. Turn it off if you want to be asked about each modified file when quitting, as in PN 2.4. **Store undo history** also keeps the undo history of documents with unsaved changes, so **Undo** still works after a restart; it takes extra disk space.

<!-- id: general.autosaveSeconds, general.maxBufferMB -->
### Autosave
**Autosave the session every** saves the session in the background at this interval, so little is lost if PN-Qt or the computer crashes; set it to 0 to save only when quitting. Documents with unsaved changes that are larger than **Autosave unsaved documents up to** are left out of the background autosave and kept only when you quit, so the autosave stays quick.

<!-- id: general.restoreFindResults -->
### Restore the Find Results
Brings back the results of your last Find in Files in the [Find Results](../panes/find-results.md) pane.

<!-- id: general.missingFiles -->
### Files that are missing on restore
What happens to files that were moved or deleted since the last session: keep a placeholder window where you can locate the file or close it, or leave them out. A missing file with unsaved changes always comes back with its text.
