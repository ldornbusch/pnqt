<!-- ui: prefs.page.integration -->
# Integration

**Tools > Options > Integration**: which file types open in PN-Qt when you open them from the file manager or Explorer. On Linux this sets the default application through your desktop's file types; on Windows it uses the registry.

## File Associations

<!-- id: integration.checkOnStart -->
### PN-Qt should check the associations when starting
At start, checks whether another program has taken over the extensions in the list below and offers to take them back. The question has a box to stop asking.

<!-- id: integration.list, integration.extension, integration.remove, integration.checkNow -->
### The extension list
The list holds the extensions PN-Qt should handle; they are registered when you close Options with **OK**. To add or change one, type the extension, choose a method and click **Edit**: on Linux, PN-Qt can become the default application or only be offered in "Open With", and on Windows the methods are Open, Edit and Edit with PN-Qt. **Remove** takes the selected extension off the list, and **Check Now** shows which extensions open in PN-Qt right now and which belong to another program.

<!-- id: integration.editWith -->
### Add PN-Qt to "Open With" / Add "Edit With..." to Explorer
On Linux, installs PN-Qt's desktop entry so the file manager offers PN-Qt for text files. On Windows, adds "Edit with PN-Qt" to the right-click menu of every file.
