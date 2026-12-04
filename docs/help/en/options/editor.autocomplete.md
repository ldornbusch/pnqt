<!-- ui: prefs.page.editor.autocomplete -->
# Autocomplete

**Tools > Options > General > Autocomplete**: the word list that completes what you type, and automatic closing of HTML and XML tags.

## AutoComplete Settings

<!-- id: autocomplete.enabled, autocomplete.keywords, autocomplete.tags -->
### The word list
**Enable AutoComplete** turns autocomplete on; **Edit > Autocomplete** (Ctrl+Space) then shows the list of matching words at the caret. **Include Scheme Keywords** adds the keywords of the document's language to the list, which otherwise only has words from the document itself. **Include Tags** adds the names of functions, classes and other symbols that ctags finds in the open documents (see [Tags](tools.tags.md)).

<!-- id: autocomplete.when, autocomplete.chars -->
### When the list opens
**AutoComplete when asked** shows the list only when you press Ctrl+Space. With **AutoComplete After**, it opens by itself as you type, once a word has as many characters as you set there.

<!-- id: autocomplete.closeTags -->
### Auto-Close HTML/XML Tags
When you type the `>` of an opening tag in HTML, XML or PHP, this inserts the matching closing tag after the caret. It works only while autocomplete is enabled.
