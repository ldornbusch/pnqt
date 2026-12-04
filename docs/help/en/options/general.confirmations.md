<!-- ui: prefs.page.general.confirmations -->
# Confirmations

**Tools > Options > General > Confirmations**: what PN-Qt does when you open a file that is already open, and which questions it asks.

## Settings

<!-- id: confirm.reopen, confirm.dropped -->
### Opening a file that is already open
**When attempting to re-open a file** decides what happens when you open a file that is already open: **Re-Open** loads it again from disk, **Ask Me** asks each time, and **Switch** (the default) just brings its window to the front. If the window has unsaved changes, you are asked before they are thrown away. **When an open file is dropped** is the same choice for a file you drag onto PN-Qt while it is already open.

<!-- id: confirm.encodingConversion -->
### Ask before converting to an encoding that loses characters
Asks before you switch a document to ANSI when it contains characters ANSI cannot store; they would be saved as question marks. The question also has a box to stop asking.
