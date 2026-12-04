<!-- ui: dialog.saveModified -->
# Save Modified Items

![The Save Modified Items dialog](../images/dialogs/save-modified.png)

Appears when you close several documents at once (File > Close All, Window > Close All Other Windows) and some have unsaved changes, so you answer once for all of them. When quitting, PN-Qt normally keeps unsaved changes in the session without asking; you see this dialog then only if Options > General > Session > *Keep unsaved changes on exit without asking* is off, or if the session could not be saved. See [Sessions](../guides/sessions.md).

<!-- id: saveModified.list -->
### Item list
Every document, project and project group with unsaved changes, with its path (or *New File* for one that was never saved) and when the file was last saved. Untick the items you don't want to save.

### Yes
Saves the ticked items, then closes. A new document asks for a name first; cancelling that stops the closing.

### No
Closes without saving anything. The changes are lost.

### Cancel
Closes nothing and takes you back to your documents.
