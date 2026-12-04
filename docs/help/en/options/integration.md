<!-- ui: prefs.page.integration -->
# Integration

Tools > Options > Integration: which file types open in PN-Qt when you open them from the file manager or Explorer. On Linux this sets the default application through your desktop's file types; on Windows it uses the registry.

## File Associations

<!-- id: integration.checkOnStart -->
### PN-Qt should check the associations when starting
At start, checks whether another program has taken over the extensions in the list below and offers to take them back. The question has a box to stop asking.

<!-- id: integration.extension -->
### Extension and Method
Type an extension and choose how PN-Qt should handle it, then click **Edit** to add it to the list or change it. On Linux, PN-Qt can become the default application or only be offered in "Open With"; on Windows the methods are Open, Edit and Edit with PN-Qt.

<!-- id: integration.remove -->
### Remove
Takes the selected extension off the list.

<!-- id: integration.list -->
### Extension list
The extensions PN-Qt should handle. They are registered when you close Options with **OK**.

<!-- id: integration.checkNow -->
### Check Now
Shows in the list which extensions open in PN-Qt right now and which belong to another program.

<!-- id: integration.editWith -->
### Add PN-Qt to "Open With" / Add "Edit With..." to Explorer
On Linux, installs PN-Qt's desktop entry so the file manager offers PN-Qt for text files. On Windows, adds "Edit with PN-Qt" to the right-click menu of every file.
