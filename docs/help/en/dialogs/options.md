<!-- ui: dialog.preferences -->
# Options

![The Options dialog](../images/dialogs/options.png)

**Tools > Options** holds all of PN-Qt's settings, sorted into pages like in Programmer's Notepad. Changes take effect as soon as you make them, so you can watch the editor while you try them. The options themselves are described on their own pages, starting with [General](../options/general.md).

<!-- id: prefs.search, prefs.results -->
### Search options
Type a few words to find a setting without knowing its page (Ctrl+F). The search looks at labels, help texts and common synonyms, and also finds keyboard shortcuts and schemes. A line below the page list says which match you are on, for example "2 of 5", or "No matches", and the matching controls on the page are highlighted. Up and Down step through the results, Enter goes to the control and Esc clears the box.

<!-- id: prefs.tree, prefs.title -->
### Page list
The option pages: **General**, **Fonts and Colours**, **Files**, **Integration**, **Tools**, **MCP Server** and **Extensions**, with their sub-pages; the name of the page you are on is shown at the top of the page itself. While you search, the list shows only the pages with matches, in bold with the number of hits.

<!-- id: prefs.resetPage, prefs.resetAll -->
### Resetting options
**Reset Page** sets the options on the current page back to their defaults. Pages with their own lists, such as **Keyboard** or **Tools**, are not affected; some have a reset button of their own. **Reset All** sets every option on every page back to its default, after asking you first.

**OK** keeps your changes: most of them are already in effect, and lists like the one on the **Tools** page are saved now. **Cancel** undoes every option change made since the dialog was opened, including resets.
