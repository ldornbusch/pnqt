<!-- ui: dialog.preferences -->
# Options

![The Options dialog](../images/dialogs/options.png)

Tools > Options holds all of PN-Qt's settings, sorted into pages like in Programmer's Notepad. Changes take effect as soon as you make them, so you can watch the editor while you try them; **Cancel** takes them back. The options themselves are described on their own pages, starting with [General](../options/general.md).

<!-- id: prefs.search -->
### Search options
Type a few words to find a setting without knowing its page (Ctrl+F). It looks at labels, help texts and common synonyms, and also finds keyboard shortcuts and schemes. Up and Down step through the results, Enter goes to the control, Esc clears the box.

<!-- id: prefs.tree -->
### Page list
The option pages: General, Fonts and Colours, Files, Integration, Tools, MCP Server and Extensions, with their sub-pages. While you search, it shows only the pages with matches, in bold with the number of hits.

<!-- id: prefs.results -->
### Search result
Appears below the page list while you search and says which match you are on, for example "2 of 5", or "No matches". The matching controls on the page are highlighted.

<!-- id: prefs.title -->
### Page title
The name of the page you are on.

## Buttons

<!-- id: prefs.resetPage -->
### Reset Page
Sets the options on the current page back to their defaults. Pages with their own lists, such as Keyboard or Tools, are not affected; some have a reset button of their own.

<!-- id: prefs.resetAll -->
### Reset All
Sets every option on every page back to its default, after asking you first.

### OK
Keeps your changes. Most of them are already in effect; lists like the Tools page are saved now.

### Cancel
Undoes every option change made since the dialog was opened, including resets.
