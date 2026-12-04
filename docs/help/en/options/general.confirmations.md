<!-- ui: prefs.page.general.confirmations -->
# Confirmations

**Tools > Options > General > Confirmations** decides what happens when you open a file that is already open, and which questions PN-Qt asks before it does something you might regret.

<!-- id: confirm.reopen, confirm.dropped, confirm.encodingConversion -->
### Re-opening files and converting encodings
**When attempting to re-open a file** sets what opening an already open file does: **Switch** (the default) brings its window to the front, **Re-Open** loads it again from disk, and **Ask Me** asks each time; unsaved changes are never thrown away without asking. **When an open file is dropped** is the same choice for a file you drag onto PN-Qt. **Ask before converting to an encoding that loses characters** warns you before switching a document to ANSI when it contains characters ANSI cannot store, which would be saved as question marks.
